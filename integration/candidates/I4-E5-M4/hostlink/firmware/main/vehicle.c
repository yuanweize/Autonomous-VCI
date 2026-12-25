// Vehicle supervisor task (hostlink-0.4.0). Every 10 ms: sample ID/PROT/pin-8, run core/vl_vehicle.c (profile, session
// supervisor, activation interlock, jobs, ELM/SLCAN engines, sleep policy), apply the result to the pins in a safe order,
// read every pin back, and kick the U10 window watchdog only while a transmit session is active and the readback agrees.
// Any readback mismatch forces the hardware-default safe state and stops the session. NOT HARDWARE-VERIFIED.
#include "board.h"
#include "hostlink.h"
#include "vl_core.h"
#include "vl_vehicle.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/task.h"
#include "nvs.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "veh";
vl_veh g_veh;
extern vl_ctx g_core;
extern nvs_handle_t g_vcid;
extern volatile bool g_elm_client, g_slcan_client;
unsigned adc_mv(int ch);
static volatile bool s_fault;
static uint64_t s_last_kick_us;
static bool s_prev_inhibit = true;

static uint64_t now_ms(void) { return (uint64_t)(esp_timer_get_time() / 1000); }

static bool p_can(void *c, uint8_t ch, const vl_frame *f) { (void)c; return can_hw_send(ch, f); }
static bool p_k(void *c, const uint8_t *b, size_t n) { (void)c; return kline_send(b, n); }
static bool p_kinit(void *c, uint8_t kind, uint8_t addr) { (void)c; return kline_start_init(kind, addr); }

// Pins driven by the supervisor (PHY_RESET_N is driven by eth_bridge_apply and only read back here).
typedef struct { int pin; bool level; } pinlvl;
static void drive(int pin, bool level) {
    gpio_set_level(pin, level);
    gpio_set_direction(pin, GPIO_MODE_INPUT_OUTPUT);
}
static void apply_pins(const vl_hw *h, bool act) {
    if (h->inhibit) drive(PIN_INHIBIT, 1);        // towards safe: gate TX first
    drive(PIN_K_BLOCK, h->k_block);
    drive(PIN_STB_A, h->stb_a);
    drive(PIN_STB_B, h->stb_b);
    drive(PIN_ACT_EN, act);
    if (!h->inhibit) drive(PIN_INHIBIT, 0);       // towards active: ungate TX (and enable U10) last
}
static bool readback(const vl_hw *h, bool act) {
    const pinlvl want[] = {{PIN_INHIBIT, h->inhibit}, {PIN_K_BLOCK, h->k_block}, {PIN_STB_A, h->stb_a}, {PIN_STB_B, h->stb_b},
                           {PIN_ACT_EN, act}, {PIN_PHY_RESET_N, g_hl.phy_active}};
    for (size_t i = 0; i < sizeof want / sizeof want[0]; i++) if ((bool)gpio_get_level(want[i].pin) != want[i].level) return false;
    return true;
}
static void force_safe(void) {
    const vl_hw s = vl_hw_safe();
    apply_pins(&s, false);
    can_hw_apply(0, 0, 0);
    can_hw_apply(1, 0, 0);
    eth_bridge_apply(false, false, VL_BP_USB);
}

static void kick(void) {
    gpio_set_level(PIN_WD_KICK, 1);
    esp_rom_delay_us(5);
    gpio_set_level(PIN_WD_KICK, 0);                // falling edge on WDI
}

static void led(uint32_t tick) {
    bool on;
    if (s_fault || g_veh.act.st == VL_ACT_FAULT) on = (tick % 100) < 10 || ((tick % 100) >= 20 && (tick % 100) < 30); // double blink
    else if (g_veh.sess.active && g_veh.sess.req.mode == VL_M_ENET) on = true;
    else if (g_veh.sess.active) on = (tick / 12) & 1;                       // ~4 Hz
    else if (g_hl.mounted || g_hl.ap_clients) on = true;
    else on = (tick / 50) & 1;                                              // 1 Hz
    gpio_set_level(PIN_LED, on);
}

static void enter_sleep(const char *why) {
    ESP_LOGW(TAG, "deep sleep (%s): wake on CAN activity (RXD low) or after %d s", why, VL_SLEEP_TIMER_S);
    force_safe();
    esp_wifi_stop();
    // release every vehicle-side pin to its pull resistor (all are safe by hardware default)
    const int pins[] = {PIN_INHIBIT, PIN_K_BLOCK, PIN_STB_A, PIN_STB_B, PIN_ACT_EN, PIN_PHY_RESET_N, PIN_WD_KICK, PIN_LED};
    for (size_t i = 0; i < sizeof pins / sizeof pins[0]; i++) gpio_set_direction(pins[i], GPIO_MODE_INPUT);
    esp_sleep_enable_ext1_wakeup_io((1ULL << PIN_TWAI0_RX) | (1ULL << PIN_TWAI1_RX), ESP_EXT1_WAKEUP_ANY_LOW);
    esp_sleep_enable_timer_wakeup((uint64_t)VL_SLEEP_TIMER_S * 1000000ULL);
    esp_deep_sleep_start();
}

static void task(void *arg) {
    (void)arg;
    TickType_t last = xTaskGetTickCount();
    uint32_t edges[2] = {can_hw_edges(0), can_hw_edges(1)};
    for (uint32_t tick = 0;; tick++) {
        vTaskDelayUntil(&last, pdMS_TO_TICKS(10));
        int32_t id = (int32_t)adc_mv(ADC_CH_ID), prot = (int32_t)adc_mv(ADC_CH_PROT) * DIV_PROT_NUM / DIV_PROT_DEN;
        int32_t pin8 = (int32_t)adc_mv(ADC_CH_ACT) * DIV_ACT_NUM;
        g_hl.prot_mv = (unsigned)prot;
        uint8_t kb[128];
        int kres;
        int kn = kline_poll(kb, sizeof kb, &kres);
        xSemaphoreTake(g_core_lock, portMAX_DELAY);
        vl_vsense *s = &g_veh.s;
        s->id_mv = id; s->prot_mv = prot; s->pin8_mv = pin8;
        s->pwr_car = gpio_get_level(PIN_PWR_ST); g_hl.pwr_car = s->pwr_car;
        s->usb_present = g_hl.vbus; s->usb_mounted = g_hl.mounted; s->wifi_clients = g_hl.ap_clients;
        s->elm_client = g_elm_client; s->slcan_client = g_slcan_client;
        s->bus_off[0] = can_hw_bus_off(0); s->bus_off[1] = can_hw_bus_off(1);
        uint8_t ch;
        vl_frame f;
        for (int i = 0; i < 64 && can_hw_take(&ch, &f); i++) vl_veh_can_rx(&g_veh, ch, &f);
        for (int c = 0; c < 2; c++) { uint32_t e = can_hw_edges((uint8_t)c); if (e != edges[c]) { edges[c] = e; g_veh.last_can_rx = now_ms(); } }
        if (kn > 0) vl_veh_k_rx(&g_veh, kb, (size_t)kn);
        if (kres) vl_veh_k_init_done(&g_veh, kres > 0);
        vl_hw h = vl_veh_step(&g_veh, now_ms(), 10);
        bool act = g_veh.act_drive;
        const char *sleep = g_veh.sleep_reason;
        uint32_t fwd[4], dropped;
        eth_bridge_stats(fwd, &dropped);
        memcpy(g_veh.br.fwd, fwd, sizeof fwd);
        g_veh.br.drop_type = dropped; g_veh.br.drop_inactive = g_veh.br.drop_len = g_veh.br.drop_src = g_veh.br.drop_loop = 0;
        xSemaphoreGive(g_core_lock);

        // apply: CAN controllers before the gate opens, the gate before the controllers close
        if (!h.inhibit) { can_hw_apply(0, h.can_a, h.can_a_bps); can_hw_apply(1, h.can_b, h.can_b_bps); }
        apply_pins(&h, act);
        if (h.inhibit) { can_hw_apply(0, h.can_a, h.can_a_bps); can_hw_apply(1, h.can_b, h.can_b_bps); }
        eth_bridge_apply(h.phy_reset_n, h.bridge, h.bridge_port);
        bool ok = readback(&h, act);
        g_hl.vehicle_isolated = h.inhibit && h.k_block && !act && !g_hl.phy_active;
        if (!ok) {
            force_safe();
            s_fault = true;
            xSemaphoreTake(g_core_lock, portMAX_DELAY);
            vl_sess_stop(&g_veh.sess, "pin_readback_mismatch");
            xSemaphoreGive(g_core_lock);
            ESP_LOGE(TAG, "pin readback mismatch: safe state forced, session stopped");
        }
        // U10 window 10.35..92.7 ms (TPS3430 table 7, CWD 10k to VDD, SET1 = 0): kick every 50 ms, never sooner than 40 ms
        uint64_t us = (uint64_t)esp_timer_get_time();
        if (s_prev_inhibit && !h.inhibit) s_last_kick_us = us;                 // watchdog window starts when SET0 goes low
        s_prev_inhibit = h.inhibit;
        if (ok && !h.inhibit && h.wd_kick && us - s_last_kick_us >= 50000) { kick(); s_last_kick_us = us; }
        led(tick);
        if (sleep) enter_sleep(sleep);
    }
}

void vehicle_console(const char *line) {
    char dev[24];
    unsigned lvl;
    if (!strcmp(line, "bench on")) {
        xSemaphoreTake(g_core_lock, portMAX_DELAY);
        g_veh.bench_unlocked = true;
        xSemaphoreGive(g_core_lock);
        ESP_LOGW(TAG, "BENCH profile unlocked until reboot (fixture only)");
    } else if (sscanf(line, "accept %u %23s", &lvl, dev) == 2 && lvl <= 2) {
        if (strcmp(dev, g_core.p.device_id)) { ESP_LOGE(TAG, "accept: device id mismatch (this unit is %s)", g_core.p.device_id); return; }
        nvs_set_u8(g_vcid, "accept", (uint8_t)lvl);
        nvs_commit(g_vcid);
        xSemaphoreTake(g_core_lock, portMAX_DELAY);
        g_veh.accept = (uint8_t)lvl;
        xSemaphoreGive(g_core_lock);
        ESP_LOGW(TAG, "acceptance level set to %u (%s): record the bench evidence for this unit", lvl, vl_accept_name((uint8_t)lvl));
    } else if (!strcmp(line, "status")) {
        xSemaphoreTake(g_core_lock, portMAX_DELAY);
        ESP_LOGI(TAG, "profile=%s accept=%u session=%s prot=%d mV id=%d mV pin8=%d mV act=%s", vl_profile_get(g_veh.pf)->key, g_veh.accept,
                 g_veh.sess.active ? vl_mode_name(g_veh.sess.req.mode) : "none", (int)g_veh.s.prot_mv, (int)g_veh.s.id_mv,
                 (int)g_veh.s.pin8_mv, vl_act_state_name(g_veh.act.st));
        xSemaphoreGive(g_core_lock);
    }
}

esp_err_t vehicle_start(void) {
    uint8_t acc = 0;
    nvs_get_u8(g_vcid, "accept", &acc);
    const vl_vplat p = {p_can, p_k, p_kinit, NULL};
    vl_veh_init(&g_veh, &p, acc > 2 ? 0 : acc);
    g_core.veh = &g_veh;
    gpio_set_level(PIN_WD_KICK, 0);
    gpio_set_direction(PIN_WD_KICK, GPIO_MODE_OUTPUT);
    esp_err_t e;
    if ((e = can_hw_init()) != ESP_OK) return e;
    if ((e = eth_bridge_init()) != ESP_OK) return e;
    if ((e = kline_init()) != ESP_OK) return e;
    if ((e = tcp_ports_start()) != ESP_OK) return e;
    ESP_LOGI(TAG, "vehicle link ready: acceptance %u (%s); vehicle side isolated until a paired client starts a session", acc,
             vl_accept_name(acc));
    return xTaskCreate(task, "vehicle", 6144, NULL, 10, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
