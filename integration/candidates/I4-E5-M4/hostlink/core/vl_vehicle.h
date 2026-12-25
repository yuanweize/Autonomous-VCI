// Vehicle-link core (hostlink-0.4.0): profile detection, session supervisor, DLC pin-8 activation interlock,
// Ethernet bridge decisions, the transmit gate every protocol engine must pass, and the /api/vehicle/* HTTP API.
// Portable C11, no heap. The firmware (S31) and the host simulator compile this same code.
#pragma once
#include "vl_bridge.h"
#include "vl_diag.h"
#include "vl_elm.h"
#include "vl_policy.h"
#include "vl_profile.h"
#include "vl_session.h"
#include "vl_slcan.h"

#define VL_ELM_PORT 35000
#define VL_SLCAN_PORT 3333
// UI/API clients renew every 2 s; a client counts as present for 4 s after a renew, and the supervisor then tolerates
// VL_S_LEASE_MS of absence, so a session started from a browser ends at most 14 s after the page went away.
#define VL_API_PRESENCE_MS 4000
// ELM327 / SLCAN: the user starts the session in the browser, then switches to the app; the first client has this long.
#define VL_FIRST_CLIENT_MS 120000

typedef struct {
    bool (*can_send)(void *ctx, uint8_t ch, const vl_frame *f);  // hardware TX queue (controller must be in normal mode)
    bool (*k_send)(void *ctx, const uint8_t *b, size_t n);
    bool (*k_init)(void *ctx, uint8_t kind, uint8_t addr);
    void *ctx;
} vl_vplat;

typedef struct {   // readings the platform updates before each vl_veh_step
    int32_t id_mv, prot_mv, pin8_mv;
    bool pwr_car, usb_present, usb_mounted;
    unsigned wifi_clients;
    bool elm_client, slcan_client;
    bool bus_off[2];
} vl_vsense;

typedef struct {
    vl_vplat p;
    vl_vio io;
    uint8_t accept;              // VL_ACC_* from the vcid partition
    bool bench_unlocked;         // typed 'bench on' on the TP8/TP9 debug console this boot (second factor for BENCH)
    vl_vsense s;
    vl_pf_track pft;
    vl_pf pf;
    uint32_t ratio_ppm;
    vl_sess sess;
    vl_hw hw;
    vl_bridge br;
    vl_act act;
    bool act_drive;              // ACT_EN level to apply
    vl_sleep sl;
    const char *sleep_reason;    // non-NULL: platform should enter deep sleep
    uint32_t sleep_idle_ms;
    uint64_t now, last_renew, last_can_rx, last_client;
    uint32_t rx[2], tx[2], tx_refused;
    vl_job job;
    vl_elm elm;
    vl_slcan slcan;
    bool elm_on, slcan_on;
    bool had_client;             // an ELM/SLCAN client connected during this session
    uint8_t prev_mode;
} vl_veh;

void vl_veh_init(vl_veh *v, const vl_vplat *p, uint8_t accept);
// One 20 ms supervisor step. Returns the hardware state to apply (also in v->hw; ACT_EN in v->act_drive).
vl_hw vl_veh_step(vl_veh *v, uint64_t now, uint32_t dt_ms);
void vl_veh_can_rx(vl_veh *v, uint8_t ch, const vl_frame *f);
void vl_veh_k_rx(vl_veh *v, const uint8_t *b, size_t n);
void vl_veh_k_init_done(vl_veh *v, bool ok);
// ELM / SLCAN TCP byte streams
void vl_veh_elm_in(vl_veh *v, const char *b, size_t n);
size_t vl_veh_elm_out(vl_veh *v, char *b, size_t cap);
void vl_veh_slcan_in(vl_veh *v, const char *b, size_t n);
size_t vl_veh_slcan_out(vl_veh *v, char *b, size_t cap);
// HTTP API below /api/vehicle (caller has checked pairing and Host). Returns the HTTP status; JSON written to out.
int vl_veh_api(vl_veh *v, const char *method, const char *path, const char *body, size_t blen, int link, char *out, size_t cap, size_t *len);
const char *vl_accept_name(uint8_t a);
