// Link B: USB 2.0 HS device (S31 UTMI PHY) behind the U13 ISOUSB211 isolator to J1, one CDC-NCM network function.
// Windows 11 binding: MS OS 2.0 descriptor with compatible ID "WINNCM" (Microsoft UsbNcm INF matches
// USB\MS_COMP_WINNCM). macOS/Linux bind the standard CDC-NCM class. NONE OF THIS IS HARDWARE-VERIFIED.
// VBUS (E5): host VBUS never crosses the barrier. main.c debounces U13 V1OK (IO47, high = isolator side 1
// powered by host VBUS) and calls usb_ncm_vbus(). The D+ pull-up only faces U13 side 2; side 1 is powered by
// the host's own VBUS, so a car-powered box cannot back-drive an unpowered host (E4 finding F-DPLUS).
#include "hostlink.h"
#include "vl_bridge.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"
#include "lwip/ip4_addr.h"
#include "tinyusb.h"
#include "tinyusb_default_config.h"
#include "tinyusb_net.h"
#include "device/dcd.h"
#include "dhcpserver/dhcpserver.h"
#include <stdlib.h>
#include <string.h>

static const char *TAG = "usb";
static esp_netif_t *s_netif;
static bool s_installed;
static uint8_t s_dev_mac[6];

// ---------------- descriptors ----------------
enum { ITF_NET = 0, ITF_NET_DATA, ITF_TOTAL };
enum { STR_LANG = 0, STR_MANU, STR_PROD, STR_SERIAL, STR_NET, STR_MAC }; // esp_tinyusb default layout (NCM only)
#define EP_NOTIF 0x81
#define EP_OUT 0x02
#define EP_IN 0x82
#define VENDOR_REQ_MS 0x01
#define CFG_LEN (TUD_CONFIG_DESC_LEN + TUD_CDC_NCM_DESC_LEN)

static const tusb_desc_device_t s_dev = {
    .bLength = sizeof(tusb_desc_device_t), .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0210, // 2.1: host reads BOS -> MS OS 2.0
    .bDeviceClass = TUSB_CLASS_MISC, .bDeviceSubClass = MISC_SUBCLASS_COMMON, .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = 0x303A, .idProduct = 0x4000, // DEVELOPMENT ONLY: production needs an owned/allocated VID:PID
    .bcdDevice = 0x0E42,                     // unique per descriptor revision: Windows caches MS OS answers per VID/PID/bcdDevice
    .iManufacturer = STR_MANU, .iProduct = STR_PROD, .iSerialNumber = STR_SERIAL, .bNumConfigurations = 1};

static const tusb_desc_device_qualifier_t s_qual = {
    .bLength = sizeof(tusb_desc_device_qualifier_t), .bDescriptorType = TUSB_DESC_DEVICE_QUALIFIER, .bcdUSB = 0x0210,
    .bDeviceClass = TUSB_CLASS_MISC, .bDeviceSubClass = MISC_SUBCLASS_COMMON, .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE, .bNumConfigurations = 1, .bReserved = 0};

static const uint8_t s_cfg_fs[] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_TOTAL, 0, CFG_LEN, 0, 500),
    TUD_CDC_NCM_DESCRIPTOR(ITF_NET, STR_NET, STR_MAC, EP_NOTIF, 64, EP_OUT, EP_IN, 64, CFG_TUD_NET_MTU)};
static const uint8_t s_cfg_hs[] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_TOTAL, 0, CFG_LEN, 0, 500),
    TUD_CDC_NCM_DESCRIPTOR(ITF_NET, STR_NET, STR_MAC, EP_NOTIF, 64, EP_OUT, EP_IN, 512, CFG_TUD_NET_MTU)};
// Last macro argument is mA: 500 mA declared (USB 2.0 maximum) because Wi-Fi TX peaks exceed 100 mA.
// First check 2026-12-22 found 100 mA declared. Real draw is NOT measured: bench item (U11 limit 590-710 mA).

#define MS_OS_20_LEN (10 + 8 + 8 + 20)
static const uint8_t s_ms_os_20[MS_OS_20_LEN] = {
    U16_TO_U8S_LE(0x000A), U16_TO_U8S_LE(MS_OS_20_SET_HEADER_DESCRIPTOR), U32_TO_U8S_LE(0x06030000), U16_TO_U8S_LE(MS_OS_20_LEN),
    U16_TO_U8S_LE(0x0008), U16_TO_U8S_LE(MS_OS_20_SUBSET_HEADER_CONFIGURATION), 0, 0, U16_TO_U8S_LE(MS_OS_20_LEN - 10),
    U16_TO_U8S_LE(0x0008), U16_TO_U8S_LE(MS_OS_20_SUBSET_HEADER_FUNCTION), ITF_NET, 0, U16_TO_U8S_LE(MS_OS_20_LEN - 18),
    U16_TO_U8S_LE(0x0014), U16_TO_U8S_LE(MS_OS_20_FEATURE_COMPATBLE_ID), 'W', 'I', 'N', 'N', 'C', 'M', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
_Static_assert(sizeof s_ms_os_20 == MS_OS_20_LEN, "MS OS 2.0 length");

#define BOS_LEN (TUD_BOS_DESC_LEN + TUD_BOS_MICROSOFT_OS_DESC_LEN)
static const uint8_t s_bos[] = {TUD_BOS_DESCRIPTOR(BOS_LEN, 1), TUD_BOS_MS_OS_20_DESCRIPTOR(MS_OS_20_LEN, VENDOR_REQ_MS)};

uint8_t const *tud_descriptor_bos_cb(void) { return s_bos; }

bool tud_vendor_control_xfer_cb(uint8_t rhport, uint8_t stage, tusb_control_request_t const *rq) {
    if (stage != CONTROL_STAGE_SETUP) return true;
    if (rq->bmRequestType_bit.type == TUSB_REQ_TYPE_VENDOR && rq->bRequest == VENDOR_REQ_MS && rq->wIndex == 7)
        return tud_control_xfer(rhport, rq, (void *)(uintptr_t)s_ms_os_20, MS_OS_20_LEN);
    return false; // stall anything else
}

// ---------------- esp_netif glue ----------------
// Frames the box sends on this netif: to the USB host, and (ENET bridge on USB) to the vehicle when addressed there.
static esp_err_t netif_tx(void *h, void *buf, size_t len) {
    (void)h;
    uint32_t m = eth_bridge_local_out(VL_BP_USB, buf, len);
    if (!(m & VL_BM(VL_BP_USB))) return ESP_OK;
    if (!g_hl.mounted) return ESP_ERR_INVALID_STATE;
    return tinyusb_net_send_sync(buf, (uint16_t)len, NULL, pdMS_TO_TICKS(100));
}
esp_err_t usb_ncm_send(const void *buf, uint16_t len) {
    if (!g_hl.mounted) return ESP_ERR_INVALID_STATE;
    return tinyusb_net_send_sync((void *)buf, len, NULL, pdMS_TO_TICKS(20));
}
void usb_ncm_local_mac(uint8_t mac[6]) { memcpy(mac, s_dev_mac, 6); }
static void netif_free_rx(void *h, void *buf) { (void)h; free(buf); }
static esp_err_t usb_rx(void *buf, uint16_t len, void *ctx) {
    (void)ctx;
    if (!s_netif) return ESP_OK;
    // layer-2 decision (core/vl_bridge.c): to the vehicle (sent inside) and/or to the box's own stack
    if (!(eth_bridge_from_host(VL_BP_USB, buf, len) & VL_BM(VL_BP_LOCAL))) return ESP_OK;
    void *copy = malloc(len); // tinyusb reuses its NTB; the stack frees through netif_free_rx
    if (!copy) return ESP_ERR_NO_MEM;
    memcpy(copy, buf, len);
    return esp_netif_receive(s_netif, copy, len, NULL);
}

static void usb_event(tinyusb_event_t *e, void *arg) {
    (void)arg;
    switch (e->id) {
    case TINYUSB_EVENT_ATTACHED:
        g_hl.mounted = true;
        esp_netif_action_connected(s_netif, NULL, 0, NULL);
        g_hl.net_up = true;
        ESP_LOGI(TAG, "configured by host: NCM up at " USB_IP);
        break;
    case TINYUSB_EVENT_DETACHED:
        g_hl.mounted = false;
        g_hl.net_up = false;
        esp_netif_action_disconnected(s_netif, NULL, 0, NULL);
        ESP_LOGI(TAG, "detached");
        break;
    default:
        break;
    }
}

void dhcps_no_gateway(esp_netif_t *n) {
    dhcps_offer_t off = 0; // clears OFFER_ROUTER / OFFER_DNS (esp_netif_lwip.c)
    esp_netif_dhcps_stop(n);
    ESP_ERROR_CHECK(esp_netif_dhcps_option(n, ESP_NETIF_OP_SET, ESP_NETIF_ROUTER_SOLICITATION_ADDRESS, &off, sizeof off));
    ESP_ERROR_CHECK(esp_netif_dhcps_option(n, ESP_NETIF_OP_SET, ESP_NETIF_DOMAIN_NAME_SERVER, &off, sizeof off));
    ESP_ERROR_CHECK(esp_netif_dhcps_start(n));
}

esp_netif_t *usb_ncm_netif(void) { return s_netif; }

esp_err_t usb_ncm_start(void) {
    uint8_t base[6], host_mac[6], dev_mac[6];
    ESP_RETURN_ON_ERROR(esp_read_mac(base, ESP_MAC_BASE), TAG, "mac");
    memcpy(host_mac, base, 6);
    host_mac[0] = (uint8_t)((host_mac[0] | 0x02) & 0xFE); // locally administered, unicast
    host_mac[5] ^= 0x5A;
    memcpy(dev_mac, host_mac, 6);
    dev_mac[5] ^= 0x01;
    memcpy(s_dev_mac, dev_mac, 6);

    esp_netif_ip_info_t ip = {0};
    ip.ip.addr = ipaddr_addr(USB_IP);
    ip.gw.addr = 0;
    ip.netmask.addr = ipaddr_addr("255.255.255.0");
    esp_netif_inherent_config_t base_cfg = {
        .flags = ESP_NETIF_DHCP_SERVER, // no DHCP client, no default route
        .ip_info = &ip, .get_ip_event = 0, .lost_ip_event = 0,
        .if_key = "USB_NCM", .if_desc = "usb-ncm", .route_prio = 1};
    memcpy(base_cfg.mac, dev_mac, 6);
    esp_netif_driver_ifconfig_t drv = {.handle = (void *)1, .transmit = netif_tx, .driver_free_rx_buffer = netif_free_rx};
    esp_netif_config_t cfg = {.base = &base_cfg, .driver = &drv, .stack = ESP_NETIF_NETSTACK_DEFAULT_ETH};
    s_netif = esp_netif_new(&cfg);
    ESP_RETURN_ON_FALSE(s_netif, ESP_FAIL, TAG, "netif");
    esp_netif_action_start(s_netif, NULL, 0, NULL);
    dhcps_no_gateway(s_netif);

    tinyusb_net_config_t net = {.on_recv_callback = usb_rx};
    memcpy(net.mac_addr, host_mac, 6);
    ESP_RETURN_ON_ERROR(tinyusb_net_init(&net), TAG, "net init");
    ESP_LOGI(TAG, "NCM host-side MAC %02x:%02x:%02x:%02x:%02x:%02x, waiting for VBUS", host_mac[0], host_mac[1], host_mac[2], host_mac[3], host_mac[4], host_mac[5]);
    return ESP_OK;
}

// Driver is installed on the first VBUS detection so the D+ pull-up never appears without VBUS.
void usb_ncm_vbus(bool present) {
    if (present && !s_installed) {
        tinyusb_config_t cfg = TINYUSB_DEFAULT_CONFIG(usb_event);
        cfg.descriptor.device = &s_dev;
        cfg.descriptor.qualifier = &s_qual;
        cfg.descriptor.full_speed_config = s_cfg_fs;
        cfg.descriptor.high_speed_config = s_cfg_hs;
        cfg.phy.self_powered = false; // VBUS handled here via V1OK, not by the GPIO monitor
        esp_err_t err = tinyusb_driver_install(&cfg);
        if (err != ESP_OK) { ESP_LOGE(TAG, "install %s", esp_err_to_name(err)); return; }
        s_installed = true;
        ESP_LOGI(TAG, "VBUS present: USB device stack started");
        return;
    }
    if (!s_installed) return;
    if (present) {
        tud_connect();
        ESP_LOGI(TAG, "VBUS back: D+ pull-up on");
    } else {
        tud_disconnect();
        dcd_event_bus_signal(0, DCD_EVENT_UNPLUGGED, false);
        g_hl.mounted = false;
        g_hl.net_up = false;
        esp_netif_action_disconnected(s_netif, NULL, 0, NULL);
        ESP_LOGI(TAG, "VBUS lost: D+ pull-up off");
    }
}
