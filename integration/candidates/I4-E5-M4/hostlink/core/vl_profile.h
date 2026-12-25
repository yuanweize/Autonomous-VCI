// Vehicle profiles, selected ONLY by the ID resistor inside the vehicle adapter (host cavity 1 KEY_IN to cavity 16 BAT).
// The firmware never guesses a vehicle from bus traffic (ICD). An unknown, open or shorted ID gives no profile and
// the vehicle side stays in the 0.3.0 safe state.
//
// Measurement (board r18): KEY_IN -> R104 100k -> ID_ADC -> R105 10k -> GND; Rid between BAT (H16) and KEY_IN.
//   ratio r = V(ID_ADC) / V(BAT) = 10k / (Rid + 110k);  V(BAT) estimated as PROT + D2 drop (ES1D, ~0.7 V at 30-60 mA).
// Codes (hostlink-0.4.0): BENCH 39k, BMW_F 91k, X181 160k, GENERIC 270k, TESLA_ETH 390k, TAHOE 560k (E96/E24, 1 %).
// Neighbouring ratios are >= 1.31x apart and a profile is accepted inside +-14 % of its nominal ratio (1 % resistors, ADC
// and diode-drop errors < 9 %, bench P7). Both fault states fall outside every window: open/KEY_IN to GND gives r = 0,
// a shorted ID resistor (KEY_IN = BAT) gives r = 0.0909, 1.355x above the highest code. (The 0.3.0 set 10k..560k put
// the short INSIDE the 10k BENCH window - found 2026-12-22, hostlink-0.4.0 review.) BENCH additionally needs the
// per-boot console unlock (vl_veh.bench_unlocked) because it is the only profile with raw transmit.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum { VL_PF_NONE = 0, VL_PF_BENCH, VL_PF_BMW_F, VL_PF_X181, VL_PF_GENERIC, VL_PF_TESLA_ETH, VL_PF_TAHOE, VL_PF_N } vl_pf;

// Session modes (bit mask in vl_profile.modes)
enum { VL_M_LISTEN = 1, VL_M_DIAG = 2, VL_M_ELM = 4, VL_M_SLCAN = 8, VL_M_ENET = 16 };
typedef enum { VL_ADDR_OBD11 = 0, VL_ADDR_BMW_EXT, VL_ADDR_NONE } vl_addr;

typedef struct {
    const char *key;         // "bmw_f"
    const char *name;        // human-readable
    uint32_t rid_ohm;        // ID resistor in the adapter
    bool vehicle;            // false only for the bench fixture
    bool can_a, can_b, kline, eth, act8;
    uint32_t can_a_bps;      // nominal rate of the diagnostic CAN on DLC 6/14
    bool raw_tx;             // raw frame transmit (SLCAN) permitted; bench fixture only
    uint8_t modes;           // VL_M_* allowed
    vl_addr addressing;      // default built-in diagnostic addressing
    const char *scope;       // what this profile is for and its limits
} vl_profile;

const vl_profile *vl_profile_get(vl_pf p);
// Classify one reading; returns VL_PF_NONE when there is no supply, no resistor, a short, or the reading falls between codes.
vl_pf vl_profile_classify(int32_t id_mv, int32_t prot_mv, uint32_t *ratio_ppm);
#define VL_D2_DROP_MV 700

// Debounce: a profile becomes stable after VL_PF_STABLE_MS of identical readings; a different reading that persists for
// VL_PF_DROP_MS drops it (an adapter swap physically takes > 1 s; a crank dip or one noisy sample must not end a session).
#define VL_PF_STABLE_MS 300
#define VL_PF_DROP_MS 200
typedef struct { vl_pf cand, stable; uint32_t ms; } vl_pf_track;
vl_pf vl_pf_step(vl_pf_track *t, vl_pf reading, uint32_t dt_ms);
