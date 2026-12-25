// Link A: local Wi-Fi SoftAP. No STA, no internet, no forwarding, no gateway/DNS in DHCP offers.
#include "hostlink.h"
#include "vl_bridge.h"
#include "esp_private/wifi.h"
#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include <string.h>

static const char *TAG = "wifi";
static esp_netif_t *s_ap;

esp_netif_t *wifi_ap_netif(void) { return s_ap; }

// Wi-Fi frames from stations: bridge decision first (ENET over Wi-Fi), then the box's own stack as before.
static esp_err_t ap_rx(void *buffer, uint16_t len, void *eb) {
    uint32_t m = eth_bridge_from_host(VL_BP_WIFI, buffer, len);   // frames for the vehicle are sent (copied) inside
    if (m & VL_BM(VL_BP_LOCAL)) return esp_netif_receive(s_ap, buffer, len, eb);
    esp_wifi_internal_free_rx_buffer(eb);
    return ESP_OK;
}
// Frames the box sends on the AP netif: to stations, and (ENET bridge on Wi-Fi) to the vehicle when addressed there.
static esp_err_t ap_tx(void *h, void *buffer, size_t len) {
    (void)h;
    uint32_t m = eth_bridge_local_out(VL_BP_WIFI, buffer, len);
    return (m & VL_BM(VL_BP_WIFI)) ? (esp_err_t)esp_wifi_internal_tx(WIFI_IF_AP, buffer, (uint16_t)len) : ESP_OK;
}
static esp_err_t ap_tx_wrap(void *h, void *buffer, size_t len, void *netstack_buf) { (void)netstack_buf; return ap_tx(h, buffer, len); }
static void ap_free(void *h, void *buffer) { (void)h; if (buffer) esp_wifi_internal_free_rx_buffer(buffer); }

static void on_wifi(void *arg, esp_event_base_t base, int32_t id, void *data) {
    (void)arg; (void)base; (void)data;
    if (id == WIFI_EVENT_AP_START) { g_hl.ap_up = true; esp_wifi_internal_reg_rxcb(WIFI_IF_AP, ap_rx); } // after the default glue
    else if (id == WIFI_EVENT_AP_STOP) g_hl.ap_up = false;
    else if (id == WIFI_EVENT_AP_STACONNECTED) g_hl.ap_clients++;
    else if (id == WIFI_EVENT_AP_STADISCONNECTED && g_hl.ap_clients) g_hl.ap_clients--;
}

esp_err_t wifi_ap_start(const char *ssid, const char *psk) {
    s_ap = esp_netif_create_default_wifi_ap(); // 192.168.4.1/24
    ESP_RETURN_ON_FALSE(s_ap, ESP_FAIL, TAG, "netif");
    const esp_netif_driver_ifconfig_t drv = {.handle = esp_netif_get_io_driver(s_ap), .transmit = ap_tx, .transmit_wrap = ap_tx_wrap,
                                             .driver_free_rx_buffer = ap_free};
    ESP_RETURN_ON_ERROR(esp_netif_set_driver_config(s_ap, &drv), TAG, "driver");
    dhcps_no_gateway(s_ap);
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_wifi_init(&init), TAG, "init");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi, NULL), TAG, "evt");
    wifi_config_t c = {0};
    strlcpy((char *)c.ap.ssid, ssid, sizeof c.ap.ssid);
    c.ap.ssid_len = (uint8_t)strlen(ssid);
    strlcpy((char *)c.ap.password, psk, sizeof c.ap.password);
    c.ap.channel = 6;
    c.ap.max_connection = 2;               // one phone + one laptop
    c.ap.authmode = WIFI_AUTH_WPA2_WPA3_PSK; // WPA3-SAE for capable clients, WPA2 for older phones
    c.ap.pmf_cfg.capable = true;
    c.ap.pmf_cfg.required = false;
    c.ap.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
    ESP_RETURN_ON_ERROR(esp_wifi_set_storage(WIFI_STORAGE_RAM), TAG, "storage"); // passphrase lives only in vcid
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_AP), TAG, "mode");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_AP, &c), TAG, "cfg");
    ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "start");
    // 15 dBm cap (units of 0.25 dBm), also fixed at compile time by CONFIG_ESP_PHY_MAX_WIFI_TX_POWER=15 so no frame
    // leaves above it. U14 budget and USB/vehicle switchover: core/vl_policy.h, sim/switchover_e5.py. Range is a bench item.
    ESP_RETURN_ON_ERROR(esp_wifi_set_max_tx_power(60), TAG, "txpower");
    strlcpy(g_hl.ssid, ssid, sizeof g_hl.ssid);
    ESP_LOGI(TAG, "SoftAP %s up at " AP_IP " (WPA2/WPA3, max 2 clients, no gateway, TX <= 15 dBm)", ssid);
    return ESP_OK;
}

void wifi_ap_set(bool on) {
    esp_err_t e = on ? esp_wifi_start() : esp_wifi_stop();
    if (on && e == ESP_OK) e = esp_wifi_set_max_tx_power(60);
    ESP_LOGI(TAG, "SoftAP %s (%s)", on ? "on" : "off: USB link configured (r15 supply policy)", esp_err_to_name(e));
}
