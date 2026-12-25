// VCI board policies for I4-E5 (r15): supply budget and the ISO 13400-3 activation-line interlock.
// Pure logic: no GPIO, no OS, no heap. The firmware feeds it pin/ADC readings and applies the result; the host
// unit tests (host/test_policy.c) drive the same code. Numbers and their sources: hostlink/docs/POWER.md.
#pragma once
#include <stdbool.h>
#include <stdint.h>

// ---------- supply budget ----------
// With no vehicle supply the whole board runs on U14 UCC33420 (5.0 V, 300 mA, 59 %). ISOUSB211 in HS mode adds
// ~110 mA per side. A configured USB link plus SoftAP TX would overload U14 (and exceed 500 mA from the host),
// also transiently while the vehicle supply is present (crank switchover to USB_ISO). Hence:
//   USB link configured by a host  -> SoftAP off (links are used one at a time)
//   USB present (V1OK)              -> Wi-Fi TX <= 15 dBm (<= 10 dBm while the vehicle Ethernet PHY is active)
//   no USB                          -> Wi-Fi TX <= 15 dBm in this image (compile-time PHY cap); 20 dBm allowed by the budget
typedef struct {
    bool usb_present;      // U13 V1OK high
    bool usb_configured;   // host has configured the NCM function
    bool vehicle_power;    // U12 ST high (CAR5 in use)
    bool phy_active;       // vehicle Ethernet PHY out of reset (never in the host-link image)
} vl_pwr_in;
typedef struct {
    bool softap_allowed;
    int8_t wifi_max_dbm;
    const char *reason;
} vl_pwr_out;
#define VL_WIFI_DBM_USB 15
#define VL_WIFI_DBM_USB_PHY 10   // USB present + PHY active: a crank switchover puts it all on U14 (budget M4)
#define VL_WIFI_DBM_VEHICLE_ONLY 20
vl_pwr_out vl_power_policy(vl_pwr_in in);

// ---------- ISO 13400-3 activation line (DLC pin 8, Q30/Q31 high side, readback ACT_ADC = pin8 / 11) ----------
// The output is off unless all of these hold; any fault after switch-on latches the output off until cleared.
#define VL_ACT_IDLE_MAX_MV 2000     // ISO 13400-3 deactivation threshold; above it something else drives pin 8
#define VL_ACT_IDLE_MIN_MV (-300)   // below it pin 8 is miswired to a negative source
#define VL_ACT_IDLE_SETTLE_MS 50    // idle window that must stay valid before switch-on
#define VL_ACT_PROT_MIN_MV 9000     // battery too low: no switch-on
#define VL_ACT_PROT_MAX_MV 16000    // 24 V jump start etc.: never on (R137 double-fault limit)
#define VL_ACT_ON_MIN_MV 5000       // ISO 13400-3 guaranteed activation level, required within the rise time
#define VL_ACT_RISE_MS 20
#define VL_ACT_SHORT_MV 4000        // while on: below this for VL_ACT_SHORT_SAMPLES samples -> short, latch off
#define VL_ACT_SHORT_SAMPLES 2
#define VL_ACT_BACKDRIVE_MV 1500    // while on: pin 8 above PROT + this -> external source, latch off

typedef enum { VL_ACT_OFF = 0, VL_ACT_ARMING, VL_ACT_ON, VL_ACT_FAULT } vl_act_state;
typedef enum {
    VL_ACTF_NONE = 0, VL_ACTF_PROFILE, VL_ACTF_PROT_LOW, VL_ACTF_PROT_HIGH, VL_ACTF_IDLE_HIGH, VL_ACTF_IDLE_NEG,
    VL_ACTF_NO_RISE, VL_ACTF_SHORT, VL_ACTF_BACKDRIVE, VL_ACTF_OVERVOLT
} vl_act_fault;
typedef struct {
    vl_act_state st;
    vl_act_fault fault;    // last refusal (OFF) or latched fault (FAULT)
    uint32_t t_ms;         // time in the current state
    uint8_t low;           // consecutive low samples while ON
    bool risen;            // pin 8 reached VL_ACT_ON_MIN_MV after switch-on
} vl_act;
typedef struct {
    bool request;          // application asks for activation
    bool profile_allows;   // an explicit, authorised vehicle profile says this vehicle uses pin 8 as DoIP activation
    int32_t pin8_mv;       // ACT_ADC reading x 11
    int32_t prot_mv;       // VIN_ADC reading x 16
    uint32_t dt_ms;        // time since the previous step (sample period)
    bool clear_fault;      // user re-arm; honoured only with request false
} vl_act_in;
// One sampling step. Returns the ACT_EN level to drive (true = Q31 on = pin 8 driven high).
bool vl_act_step(vl_act *a, const vl_act_in *in);
const char *vl_act_state_name(vl_act_state s);
const char *vl_act_fault_name(vl_act_fault f);
