// Vehicle session supervisor: the only place that decides the vehicle-side hardware state.
// Pure logic (no GPIO/OS). The firmware applies the returned vl_hw every 20 ms and reads it back; any mismatch is a
// fault and the box returns to the safe state. Default and on every refusal/stop: the hostlink-0.3.0 safe state
// (INHIBIT/K_BLOCK/STB high, PHY in reset, pin 8 off, watchdog disabled).
//
// Gate order (engineering/SOP.md section 3, BLOCKERS.md): a unit's acceptance level lives in its vcid partition and is
// raised ONLY from the wired debug console (TP8/TP9 pogo pins) after the bench records exist:
//   level 0  new unit             -> bench fixture profile only
//   level 1  ACCEPTANCE P0-P12 OK -> vehicle profiles: passive listen-only (CAN controllers listen-only, TX gated)
//   level 2  transport validated  -> vehicle profiles: built-in read-only diagnosis, ELM327 port, ENET bridge, pin 8
#pragma once
#include "vl_bridge.h"
#include "vl_policy.h"
#include "vl_profile.h"

enum { VL_ACC_NONE = 0, VL_ACC_BENCH = 1, VL_ACC_TRANSPORT = 2 };

typedef struct {
    uint8_t mode;          // exactly one VL_M_* bit
    vl_bport port;         // ENET: host link to bridge (VL_BP_USB / VL_BP_WIFI); other modes: informational
    uint8_t can_ch;        // 0 = CAN A (DLC 6/14), 1 = CAN B (bench 2/10)
    uint32_t can_bps;      // 0 = profile default
    bool confirm;          // user acknowledged the mode's on-screen warning
    bool allow_maint;      // ELM327 / built-in: clearing fault memory permitted (separate explicit choice)
} vl_sess_req;

typedef struct {
    uint64_t now;
    vl_pf pf;              // stable profile (vl_pf_step)
    int32_t prot_mv;
    bool pwr_car;          // CAR5 powers the board (TPS2121 ST)
    bool usb_mounted;      // NCM configured by a host
    unsigned wifi_clients;
    bool client_alive;     // the mode's client is present (ELM/SLCAN TCP connected, API renewed, bridge port up)
    vl_act_state act;
    uint8_t accept;        // VL_ACC_*
    bool bus_off;          // CAN controller of the session channel went bus-off
    bool bench_unlocked;   // per-boot debug-console unlock, required for the BENCH profile
} vl_sess_in;

typedef struct {
    bool inhibit, k_block, stb_a, stb_b, phy_reset_n, act_request, wd_kick;
    uint8_t can_a, can_b;  // 0 off, 1 listen-only, 2 normal (ACK and transmit)
    uint32_t can_a_bps, can_b_bps;
    bool bridge;
    vl_bport bridge_port;
    bool tx_allowed;       // core may queue CAN/K frames (still subject to vl_uds policy)
    bool raw_tx;           // SLCAN raw frames may be sent (bench fixture only)
    bool kline;            // K-line driver may run
} vl_hw;

typedef struct {
    bool active;
    vl_sess_req req;
    vl_pf pf;
    uint64_t started, last_alive, low_since, nopwr_since;
    const char *stop_reason;
    uint32_t starts, stops;
} vl_sess;

#define VL_S_START_MIN_MV 10000   // PROT (battery ~10.7 V)
#define VL_S_ENET_MIN_MV 11000    // ENET bridge start (battery ~11.7 V); programming needs a charger regardless
#define VL_S_MAX_MV 15500
#define VL_S_STOP_LOW_MV 9000
#define VL_S_STOP_HIGH_MV 16000
#define VL_S_DEBOUNCE_MS 500
#define VL_S_LEASE_MS 10000

vl_hw vl_hw_safe(void);
// Start a session. Returns NULL when started, else the refusal reason (session unchanged).
const char *vl_sess_start(vl_sess *s, const vl_sess_req *r, const vl_sess_in *in);
void vl_sess_stop(vl_sess *s, const char *why);
// Evaluate one step; stops the session on any violated condition. Returns the hardware state to apply.
vl_hw vl_sess_step(vl_sess *s, const vl_sess_in *in);
const char *vl_mode_name(uint8_t mode);
uint8_t vl_mode_parse(const char *s);

// ---------- parked-vehicle sleep (board deep sleep; wake on CAN activity via TCAN1044A standby RXD, or timer) ----------
typedef struct {
    uint64_t now;
    bool session, usb_present, pwr_car;
    unsigned wifi_clients;
    int32_t prot_mv;
    uint64_t last_can_rx, last_client;  // ms timestamps (0 = never)
    uint32_t idle_ms;                    // VL_SLEEP_IDLE_MS normally, VL_SLEEP_PROBE_MS right after a timer wake
} vl_sleep_in;
typedef struct { uint64_t low_since; } vl_sleep;
#define VL_SLEEP_IDLE_MS 300000u
#define VL_SLEEP_PROBE_MS 3000u
#define VL_SLEEP_CHARGING_MV 12600   // PROT with the alternator running (battery ~13.3 V): stay awake
#define VL_SLEEP_BATT_MV 11300       // PROT for battery ~12.0 V (about 50 % charge): protect the battery
#define VL_SLEEP_BATT_MS 120000u
#define VL_SLEEP_TIMER_S 60          // timer wake period while asleep
// NULL = stay awake, else the reason to enter deep sleep now.
const char *vl_sleep_step(vl_sleep *s, const vl_sleep_in *in);
