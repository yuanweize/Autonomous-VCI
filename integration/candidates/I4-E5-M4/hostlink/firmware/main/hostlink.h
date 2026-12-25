#pragma once
#include "esp_err.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "vl_can.h"
#include <stdbool.h>
#include <stdint.h>

#define USB_IP "192.168.7.1"   // box on the USB-NCM link; host gets 192.168.7.2 by DHCP, no gateway, no DNS
#define AP_IP "192.168.4.1"    // box on the Wi-Fi SoftAP link; clients 192.168.4.2.., no gateway, no DNS
#define FW_VERSION "hostlink-0.4.0"

typedef struct {
    volatile bool vbus, mounted, net_up;
    volatile unsigned vbus_mv, prot_mv;
    volatile bool ap_up;
    volatile unsigned ap_clients;
    char ssid[33];
    volatile bool vehicle_isolated;
    volatile bool pwr_car;     // E5: TPS2121 ST high = vehicle (CAR5) supply in use
    volatile bool phy_active;  // vehicle Ethernet PHY out of reset (ENET session)
    unsigned boot_count;
} hl_state;
extern hl_state g_hl;
extern SemaphoreHandle_t g_core_lock;   // guards g_core (vl_core) and g_veh (vl_vehicle)

esp_err_t usb_ncm_start(void);         // TinyUSB NCM on J1 + esp_netif + DHCP server
void usb_ncm_vbus(bool present);       // called by the V1OK monitor (connect / disconnect D+ pull-up)
esp_netif_t *usb_ncm_netif(void);
void usb_ncm_local_mac(uint8_t mac[6]);
esp_err_t usb_ncm_send(const void *buf, uint16_t len); // bridge: vehicle -> USB host
esp_err_t wifi_ap_start(const char *ssid, const char *psk);
void wifi_ap_set(bool on);             // E5 power budget: stop/start the SoftAP
esp_netif_t *wifi_ap_netif(void);
esp_err_t http_start(void);
void dhcps_no_gateway(esp_netif_t *n); // DHCP offers carry no router and no DNS option

// vehicle side (vehicle.c, can_hw.c, eth_bridge.c, kline.c, tcp_ports.c)
esp_err_t vehicle_start(void);
void vehicle_console(const char *line);          // debug-console commands (TP8/TP9 only)
esp_err_t can_hw_init(void);
void can_hw_apply(uint8_t ch, uint8_t mode, uint32_t bps);  // 0 off, 1 listen-only, 2 normal
bool can_hw_send(uint8_t ch, const vl_frame *f);
bool can_hw_take(uint8_t *ch, vl_frame *f);      // received frames, task context
bool can_hw_bus_off(uint8_t ch);
uint32_t can_hw_edges(uint8_t ch);               // RXD falling edges seen while the controller is off (standby wake pattern)
esp_err_t eth_bridge_init(void);
void eth_bridge_apply(bool phy_on, bool bridge, int host_port);
// Bridge hooks for the host-link drivers. Return a VL_BM() mask; frames for the vehicle are sent inside.
uint32_t eth_bridge_from_host(int port, const uint8_t *buf, size_t len);
uint32_t eth_bridge_local_out(int port, const uint8_t *buf, size_t len);
void eth_bridge_to_car(const uint8_t *buf, size_t len);
void eth_bridge_stats(uint32_t fwd[4], uint32_t *dropped);
esp_err_t kline_init(void);
bool kline_send(const uint8_t *b, size_t n);
bool kline_start_init(uint8_t kind, uint8_t addr);
int kline_poll(uint8_t *b, size_t cap, int *init_result);   // bytes received; init_result 1 ok, -1 failed, 0 none
esp_err_t tcp_ports_start(void);
