// Vehicle Ethernet (LAN8742A, RMII, 50 MHz REFCLKO from the PHY into GPIO13) and the layer-2 bridge datapath.
// The forwarding decisions are core/vl_bridge.c (host-tested); this file only moves bytes. The EMAC is not attached
// to lwIP: the box has no IP address on the vehicle side and does not route. NOT HARDWARE-VERIFIED.
#include "board.h"
#include "hostlink.h"
#include "vl_bridge.h"
#include "driver/gpio.h"
#include "esp_eth.h"
#include "esp_eth_mac_esp.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_private/wifi.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/task.h"
#include <stdlib.h>
#include <string.h>

static const char *TAG = "eth";
static vl_bridge s_br;
static SemaphoreHandle_t s_br_lock;
static esp_eth_handle_t s_eth;
static esp_eth_mac_t *s_mac;
static esp_eth_phy_t *s_phy;
static bool s_on;

static uint64_t now_ms(void) { return (uint64_t)(esp_timer_get_time() / 1000); }

static uint32_t decide(vl_bport in, const uint8_t *b, size_t n) {
    xSemaphoreTake(s_br_lock, portMAX_DELAY);
    uint32_t m = vl_br_decide(&s_br, in, b, n, now_ms());
    xSemaphoreGive(s_br_lock);
    return m;
}

void eth_bridge_to_car(const uint8_t *buf, size_t len) {
    if (s_eth && s_on) esp_eth_transmit(s_eth, (void *)buf, len);   // copied into DMA buffers before return
}

// vehicle -> host links / box. The driver hands us ownership of `buf`.
static esp_err_t car_rx(esp_eth_handle_t h, uint8_t *buf, uint32_t len, void *priv) {
    (void)h; (void)priv;
    uint32_t m = decide(VL_BP_CAR, buf, len);
    if (m & VL_BM(VL_BP_USB)) usb_ncm_send(buf, (uint16_t)len);
    if (m & VL_BM(VL_BP_WIFI)) esp_wifi_internal_tx(WIFI_IF_AP, buf, (uint16_t)len);
    if (m & VL_BM(VL_BP_LOCAL)) {
        if (s_br.host == VL_BP_USB) { esp_netif_receive(usb_ncm_netif(), buf, len, NULL); return ESP_OK; } // stack frees buf
        esp_netif_receive(wifi_ap_netif(), buf, len, NULL);   // CONFIG_LWIP_L2_TO_L3_COPY: copied, still ours
    }
    free(buf);
    return ESP_OK;
}

uint32_t eth_bridge_from_host(int port, const uint8_t *buf, size_t len) {
    uint32_t m = decide((vl_bport)port, buf, len);
    if (m & VL_BM(VL_BP_CAR)) eth_bridge_to_car(buf, len);
    return m;
}

uint32_t eth_bridge_local_out(int port, const uint8_t *buf, size_t len) {
    xSemaphoreTake(s_br_lock, portMAX_DELAY);
    uint32_t m = vl_br_local_out(&s_br, (vl_bport)port, buf, len, now_ms());
    xSemaphoreGive(s_br_lock);
    if (m & VL_BM(VL_BP_CAR)) eth_bridge_to_car(buf, len);
    return m;
}

void eth_bridge_stats(uint32_t fwd[4], uint32_t *dropped) {
    xSemaphoreTake(s_br_lock, portMAX_DELAY);
    memcpy(fwd, s_br.fwd, sizeof s_br.fwd);
    *dropped = s_br.drop_inactive + s_br.drop_type + s_br.drop_len + s_br.drop_src + s_br.drop_loop;
    xSemaphoreGive(s_br_lock);
}

esp_err_t eth_bridge_init(void) {
    s_br_lock = xSemaphoreCreateMutex();
    if (!s_br_lock) return ESP_ERR_NO_MEM;
    vl_br_init(&s_br);
    usb_ncm_local_mac(s_br.local_mac[VL_BP_USB]);
    esp_read_mac(s_br.local_mac[VL_BP_WIFI], ESP_MAC_WIFI_SOFTAP);
    return ESP_OK;
}

static void phy_down(void) {
    if (s_eth) {
        esp_eth_stop(s_eth);
        esp_eth_driver_uninstall(s_eth);
        s_eth = NULL;
    }
    if (s_phy) { s_phy->del(s_phy); s_phy = NULL; }
    if (s_mac) { s_mac->del(s_mac); s_mac = NULL; }
    gpio_set_level(PIN_PHY_RESET_N, 0);
    s_on = false;
    g_hl.phy_active = false;
}

static void phy_up(void) {
    gpio_set_level(PIN_PHY_RESET_N, 1);
    vTaskDelay(pdMS_TO_TICKS(30));          // LAN8742A: configuration straps latched, PLL locked after reset release
    eth_mac_config_t mc = ETH_MAC_DEFAULT_CONFIG();
    eth_esp32_emac_config_t ec = ETH_ESP32_EMAC_DEFAULT_CONFIG();
    ec.smi_gpio.mdc_num = PIN_MDC;
    ec.smi_gpio.mdio_num = PIN_MDIO;
    ec.interface = EMAC_DATA_INTERFACE_RMII;
    ec.clock_config.rmii.clock_mode = EMAC_CLK_EXT_IN;
    ec.clock_config.rmii.clock_gpio = PIN_RMII_CLK;
    ec.emac_dataif_gpio.rmii.tx_en_num = PIN_RMII_TX_EN;
    ec.emac_dataif_gpio.rmii.txd0_num = PIN_RMII_TXD0;
    ec.emac_dataif_gpio.rmii.txd1_num = PIN_RMII_TXD1;
    ec.emac_dataif_gpio.rmii.crs_dv_num = PIN_RMII_CRS_DV;
    ec.emac_dataif_gpio.rmii.rxd0_num = PIN_RMII_RXD0;
    ec.emac_dataif_gpio.rmii.rxd1_num = PIN_RMII_RXD1;
    eth_phy_config_t pc = ETH_PHY_DEFAULT_CONFIG();
    pc.phy_addr = ETH_PHY_ADDR;
    pc.reset_gpio_num = -1;                 // reset is owned by the session supervisor (PIN_PHY_RESET_N)
    s_mac = esp_eth_mac_new_esp32(&ec, &mc);
    s_phy = esp_eth_phy_new_generic(&pc);   // LAN8742A is IEEE 802.3 clause 22 compliant; auto-MDIX on by default
    if (!s_mac || !s_phy) { ESP_LOGE(TAG, "mac/phy alloc failed"); phy_down(); return; }
    esp_eth_config_t cfg = ETH_DEFAULT_CONFIG(s_mac, s_phy);
    if (esp_eth_driver_install(&cfg, &s_eth) != ESP_OK) { ESP_LOGE(TAG, "driver install failed (PHY not answering?)"); s_eth = NULL; phy_down(); return; }
    bool prom = true;
    esp_eth_ioctl(s_eth, ETH_CMD_S_PROMISCUOUS, &prom);
    esp_eth_update_input_path(s_eth, car_rx, NULL);
    if (esp_eth_start(s_eth) != ESP_OK) { ESP_LOGE(TAG, "start failed"); phy_down(); return; }
    s_on = true;
    g_hl.phy_active = true;
    ESP_LOGI(TAG, "vehicle Ethernet up (bridge decisions: core/vl_bridge.c)");
}

void eth_bridge_apply(bool phy_on, bool bridge, int host_port) {
    if (phy_on && !s_on) phy_up();
    if (!phy_on && (s_on || s_eth)) phy_down();
    xSemaphoreTake(s_br_lock, portMAX_DELAY);
    vl_br_set(&s_br, bridge && s_on, (vl_bport)host_port, now_ms());
    xSemaphoreGive(s_br_lock);
}
