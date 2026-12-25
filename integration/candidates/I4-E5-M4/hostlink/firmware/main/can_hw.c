// S31 on-chip CAN FD controllers 0/1 (IDF esp_twai on-chip driver). Mode changes recreate the node: listen-only is a
// node flag (no ACK, no TX at controller level) in addition to the hardware INHIBIT gate. NOT HARDWARE-VERIFIED.
// twai_node_transmit() keeps a pointer to the frame until it is sent, so frames come from a per-channel ring that is
// larger than the TX queue plus the controller's TX buffers.
#include "board.h"
#include "hostlink.h"
#include "esp_log.h"
#include "esp_twai.h"
#include "esp_twai_onchip.h"
#include "driver/gpio.h"
#include "freertos/queue.h"
#include <string.h>

static const char *TAG = "can";
#define TXQ 16
#define RING 64
typedef struct { twai_frame_t f; uint8_t d[64]; } txslot;
typedef struct {
    twai_node_handle_t node;
    uint8_t mode;
    uint32_t bps;
    txslot ring[RING];
    unsigned next;
    volatile bool bus_off;
    volatile uint32_t edges;
    bool edge_isr;
} chan;
static chan s_ch[2];
static QueueHandle_t s_rxq;
static const int TXP[2] = {PIN_TWAI0_TX, PIN_TWAI1_TX}, RXP[2] = {PIN_TWAI0_RX, PIN_TWAI1_RX};

typedef struct { uint8_t ch; vl_frame f; } rxitem;

static bool IRAM_ATTR on_rx(twai_node_handle_t h, const twai_rx_done_event_data_t *e, void *u) {
    (void)e;
    rxitem it = {.ch = (uint8_t)(uintptr_t)u};
    twai_frame_t rx = {.buffer = it.f.data, .buffer_len = sizeof it.f.data};
    if (twai_node_receive_from_isr(h, &rx) != ESP_OK) return false;
    it.f.id = rx.header.id; it.f.ext = rx.header.ide; it.f.fd = rx.header.fdf; it.f.brs = rx.header.brs;
    unsigned n = rx.header.fdf ? twaifd_dlc2len(rx.header.dlc) : (rx.header.dlc > 8 ? 8 : rx.header.dlc);
    it.f.len = (uint8_t)(n > 64 ? 64 : n);
    if (rx.header.rtr) return false;
    BaseType_t w = pdFALSE;
    xQueueSendFromISR(s_rxq, &it, &w);
    return w == pdTRUE;
}
static bool IRAM_ATTR on_state(twai_node_handle_t h, const twai_state_change_event_data_t *e, void *u) {
    (void)h;
    if (e->new_sta == TWAI_ERROR_BUS_OFF) s_ch[(uintptr_t)u].bus_off = true;
    return false;
}
static void IRAM_ATTR on_edge(void *u) { s_ch[(uintptr_t)u].edges++; }

static void edge_watch(uint8_t ch, bool on) {
    if (on == s_ch[ch].edge_isr) return;
    if (on) {
        gpio_reset_pin(RXP[ch]);
        gpio_set_direction(RXP[ch], GPIO_MODE_INPUT);
        gpio_set_intr_type(RXP[ch], GPIO_INTR_NEGEDGE);
        gpio_isr_handler_add(RXP[ch], on_edge, (void *)(uintptr_t)ch);
        gpio_intr_enable(RXP[ch]);
    } else {
        gpio_intr_disable(RXP[ch]);
        gpio_isr_handler_remove(RXP[ch]);
    }
    s_ch[ch].edge_isr = on;
}

esp_err_t can_hw_init(void) {
    s_rxq = xQueueCreate(128, sizeof(rxitem));
    if (!s_rxq) return ESP_ERR_NO_MEM;
    esp_err_t e = gpio_install_isr_service(0);
    if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) return e;
    for (uint8_t c = 0; c < 2; c++) {
        gpio_set_level(TXP[c], 1);                      // recessive; U4 holds TXD recessive anyway while INHIBIT is high
        gpio_set_direction(TXP[c], GPIO_MODE_OUTPUT);
        edge_watch(c, true);
    }
    return ESP_OK;
}

static void node_off(uint8_t ch) {
    chan *c = &s_ch[ch];
    if (!c->node) return;
    twai_node_disable(c->node);
    twai_node_delete(c->node);
    c->node = NULL;
    gpio_set_level(TXP[ch], 1);
    gpio_set_direction(TXP[ch], GPIO_MODE_OUTPUT);
}

void can_hw_apply(uint8_t ch, uint8_t mode, uint32_t bps) {
    chan *c = &s_ch[ch & 1];
    if (mode == c->mode && (mode == 0 || bps == c->bps)) return;
    node_off(ch);
    c->mode = 0; c->bus_off = false;
    if (mode == 0) { edge_watch(ch, true); ESP_LOGI(TAG, "ch%u off", ch); return; }
    edge_watch(ch, false);
    twai_onchip_node_config_t cfg = {
        .io_cfg = {.tx = TXP[ch], .rx = RXP[ch], .quanta_clk_out = -1, .bus_off_indicator = -1},
        .bit_timing = {.bitrate = bps ? bps : 500000, .sp_permill = 800},
        .data_timing = {.bitrate = 2000000, .sp_permill = 750},
        .fail_retry_cnt = 3,
        .tx_queue_depth = TXQ,
        .flags = {.enable_listen_only = mode == 1, .no_receive_rtr = 1},
    };
    if (twai_new_node_onchip(&cfg, &c->node) != ESP_OK) { c->node = NULL; ESP_LOGE(TAG, "ch%u create failed", ch); return; }
    const twai_event_callbacks_t cb = {.on_rx_done = on_rx, .on_state_change = on_state};
    twai_node_register_event_callbacks(c->node, &cb, (void *)(uintptr_t)ch);
    if (twai_node_enable(c->node) != ESP_OK) { node_off(ch); ESP_LOGE(TAG, "ch%u enable failed", ch); return; }
    c->mode = mode; c->bps = bps;
    ESP_LOGI(TAG, "ch%u %s %u bit/s", ch, mode == 1 ? "listen-only" : "normal", (unsigned)bps);
}

bool can_hw_send(uint8_t ch, const vl_frame *f) {
    chan *c = &s_ch[ch & 1];
    if (!c->node || c->mode != 2 || c->bus_off) return false;
    txslot *s = &c->ring[c->next++ % RING];
    memcpy(s->d, f->data, f->len);
    memset(&s->f, 0, sizeof s->f);
    s->f.header.id = f->id; s->f.header.ide = f->ext; s->f.header.fdf = f->fd; s->f.header.brs = f->fd && f->brs;
    s->f.header.dlc = twaifd_len2dlc(f->len);
    s->f.buffer = s->d; s->f.buffer_len = f->len;
    return twai_node_transmit(c->node, &s->f, 0) == ESP_OK;
}

bool can_hw_take(uint8_t *ch, vl_frame *f) {
    rxitem it;
    if (xQueueReceive(s_rxq, &it, 0) != pdTRUE) return false;
    *ch = it.ch; *f = it.f;
    return true;
}
bool can_hw_bus_off(uint8_t ch) { return s_ch[ch & 1].bus_off; }
uint32_t can_hw_edges(uint8_t ch) { return s_ch[ch & 1].edges; }
