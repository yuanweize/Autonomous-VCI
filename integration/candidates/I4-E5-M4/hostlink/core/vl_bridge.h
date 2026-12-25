// Layer-2 bridge between the vehicle Ethernet (LAN8742A, DLC 3/11 + 12/13) and ONE host link (USB CDC-NCM or the
// Wi-Fi SoftAP), so an authorised OEM tool on the computer/phone talks to the vehicle exactly as over a plain
// diagnostic Ethernet cable (BMW "ENET", ISO 13400 DoIP, Tesla diagnostic Ethernet). The box does not interpret or
// modify diagnostic traffic and does not route (no IP forwarding, no NAT); it only switches frames.
// The box's own management interface on the selected host link (LOCAL) stays reachable on the same segment.
// Pure decision logic: the platform moves the bytes. Bridging is off unless the session supervisor enables it.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum { VL_BP_CAR = 0, VL_BP_USB, VL_BP_WIFI, VL_BP_LOCAL, VL_BP_N } vl_bport;
#define VL_BM(p) (1u << (p))
#define VL_BR_MACS 32
#define VL_BR_AGE_MS 300000u
#define VL_BR_MIN 14
#define VL_BR_MAX 1518   // untagged frame incl. header, excl. FCS

typedef struct { uint8_t mac[6]; uint8_t port; bool used; uint64_t seen; } vl_br_mac;
typedef struct {
    bool active;           // set by the supervisor
    vl_bport host;         // VL_BP_USB or VL_BP_WIFI while active
    uint8_t local_mac[VL_BP_N][6]; // MAC of the box's own netif on each host link
    vl_br_mac tab[VL_BR_MACS];
    uint32_t fwd[VL_BP_N], drop_inactive, drop_type, drop_len, drop_src, drop_loop;
} vl_bridge;

void vl_br_init(vl_bridge *b);
void vl_br_set(vl_bridge *b, bool active, vl_bport host, uint64_t now); // flushes the table on any change
// Decide where a frame received on `in` goes. Returns a mask of VL_BM(port); 0 = drop.
// Without an active bridge a host-link frame goes to LOCAL only and a vehicle frame is dropped (0.3.0 behaviour).
uint32_t vl_br_decide(vl_bridge *b, vl_bport in, const uint8_t *frame, size_t len, uint64_t now);
// Frames the box itself sends on the bridged host link's netif (DHCP offers, ARP replies, its web UI): where they go.
// Without an active bridge (or from the other host link): that host link only. Never to the vehicle unless IP/ARP.
uint32_t vl_br_local_out(vl_bridge *b, vl_bport netif_port, const uint8_t *frame, size_t len, uint64_t now);
