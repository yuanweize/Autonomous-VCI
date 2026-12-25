// See vl_profile.h. Adapter pin-outs: DFM/HARNESS.md and DFM/harness/loom-e5.csv; coverage limits: docs/VEHICLES.md.
#include "vl_profile.h"
#include <stddef.h>

#define ALL_M (VL_M_LISTEN | VL_M_DIAG | VL_M_ELM | VL_M_SLCAN | VL_M_ENET)
static const vl_profile P[VL_PF_N] = {
    [VL_PF_NONE] = {"none", "no adapter / unknown ID", 0, true, false, false, false, false, false, 0, false, 0, VL_ADDR_NONE,
                    "No valid ID resistor: vehicle side stays isolated."},
    [VL_PF_BENCH] = {"bench", "BENCH fixture", 39000, false, true, true, true, true, true, 500000, true, ALL_M, VL_ADDR_OBD11,
                     "Bench fixture only (ACCEPTANCE P5/P9/P10): every channel, raw transmit and pin-8 activation into fixture loads. Needs the per-boot 'bench on' console unlock as a second factor."},
    [VL_PF_BMW_F] = {"bmw_f", "BMW F/G series (F11 first target)", 91000, true, true, false, false, true, true, 500000, false,
                     VL_M_LISTEN | VL_M_DIAG | VL_M_ELM | VL_M_SLCAN | VL_M_ENET, VL_ADDR_BMW_EXT,
                     "D-CAN 6/14 500 kbit/s (built-in read-only diagnosis, BMW extended addressing); ENET 3/11+12/13 with pin-8 "
                     "activation as a transparent bridge for authorised BMW tools (ISTA, E-Sys). No K-line on this adapter."},
    [VL_PF_X181] = {"tesla_x181", "Tesla Model 3/Y X181 CAN tap", 160000, true, true, false, false, false, false, 500000, false,
                    VL_M_LISTEN | VL_M_SLCAN, VL_ADDR_NONE, "Listen-only CAN on 6/14 (no transmit, no diagnosis)."},
    [VL_PF_GENERIC] = {"obd2", "Generic OBD-II (SAE J1962)", 270000, true, true, false, true, false, false, 500000, false,
                       VL_M_LISTEN | VL_M_DIAG | VL_M_ELM | VL_M_SLCAN, VL_ADDR_OBD11,
                       "Legislated OBD-II: ISO 15765-4 CAN 6/14 (500/250 kbit/s, 11/29-bit) and ISO 9141-2 / 14230-4 K-line 7. "
                       "Pins 3/11/12/13 and 8 are NOT connected in this adapter (other makes use them for other buses)."},
    [VL_PF_TESLA_ETH] = {"tesla_eth", "Tesla diagnostic Ethernet", 390000, true, false, false, false, true, false, 0, false,
                         VL_M_ENET, VL_ADDR_NONE, "Two Ethernet pairs as a transparent bridge for Tesla's own authorised tool; no CAN."},
    [VL_PF_TAHOE] = {"gm_x84", "GM full-size (Tahoe) HS-CAN", 560000, true, true, false, false, false, false, 500000, false,
                     VL_M_LISTEN | VL_M_DIAG | VL_M_ELM | VL_M_SLCAN, VL_ADDR_OBD11,
                     "HS-GMLAN 6/14 (OBD-II and read-only UDS). SW-CAN on pin 1 is not supported by this hardware."},
};

const vl_profile *vl_profile_get(vl_pf p) { return (unsigned)p < VL_PF_N ? &P[p] : &P[VL_PF_NONE]; }

vl_pf vl_profile_classify(int32_t id_mv, int32_t prot_mv, uint32_t *ratio_ppm) {
    if (ratio_ppm) *ratio_ppm = 0;
    if (prot_mv < 6000) return VL_PF_NONE;        // no (or far too low) vehicle supply: ID cannot be read
    int64_t vb = (int64_t)prot_mv + VL_D2_DROP_MV;
    if (id_mv < 0) id_mv = 0;
    uint32_t r = (uint32_t)((int64_t)id_mv * 1000000 / vb);
    if (ratio_ppm) *ratio_ppm = r;
    vl_pf best = VL_PF_NONE;
    uint64_t best_q = 0;
    for (int i = 1; i < VL_PF_N; i++) {
        uint64_t nom = 10000ull * 1000000ull / (P[i].rid_ohm + 110000ull); // ppm
        // accept r within [nom/1.14, nom*1.14]
        if ((uint64_t)r * 114 >= nom * 100 && (uint64_t)r * 100 <= nom * 114) {
            uint64_t q = r > nom ? (uint64_t)r * 1000 / nom : nom * 1000 / (r ? r : 1);
            if (best == VL_PF_NONE || q < best_q) { best = (vl_pf)i; best_q = q; }
        }
    }
    return best;
}

vl_pf vl_pf_step(vl_pf_track *t, vl_pf reading, uint32_t dt_ms) {
    if (reading == t->stable) { t->cand = reading; t->ms = 0; return t->stable; }
    if (reading != t->cand) { t->cand = reading; t->ms = 0; return t->stable; }
    t->ms += dt_ms;
    if (t->stable != VL_PF_NONE) { if (t->ms >= VL_PF_DROP_MS) { t->stable = VL_PF_NONE; t->ms = 0; } }
    else if (t->ms >= VL_PF_STABLE_MS) t->stable = reading;
    return t->stable;
}
