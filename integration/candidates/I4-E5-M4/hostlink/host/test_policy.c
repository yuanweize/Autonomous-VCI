// Unit + randomized invariant tests for core/vl_policy.c (host, ASan/UBSan). SIMULATION ONLY.
#include "../core/vl_policy.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int n_ok, n_fail;
#define CHECK(c, msg) do { if (c) n_ok++; else { n_fail++; fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, msg); } } while (0)

static bool step(vl_act *a, bool req, bool prof, int pin8, int prot, unsigned dt, bool clr) {
    vl_act_in in = {req, prof, pin8, prot, dt, clr};
    return vl_act_step(a, &in);
}
// run n samples of 5 ms with fixed readings; return the last output
static bool run(vl_act *a, int n, bool req, bool prof, int pin8, int prot) {
    bool o = false;
    for (int i = 0; i < n; i++) o = step(a, req, prof, pin8, prot, 5, false);
    return o;
}

static void power(void) {
    vl_pwr_out o;
    o = vl_power_policy((vl_pwr_in){false, false, true, false});
    CHECK(o.softap_allowed && o.wifi_max_dbm == 20, "vehicle only: SoftAP allowed, 20 dBm by budget");
    o = vl_power_policy((vl_pwr_in){true, false, false, false});
    CHECK(o.softap_allowed && o.wifi_max_dbm == 15, "USB charger only: SoftAP at 15 dBm");
    o = vl_power_policy((vl_pwr_in){true, false, true, false});
    CHECK(o.softap_allowed && o.wifi_max_dbm == 15, "USB present + vehicle: 15 dBm (crank switchover onto U14)");
    o = vl_power_policy((vl_pwr_in){true, true, false, false});
    CHECK(!o.softap_allowed, "USB configured, USB-only: SoftAP off");
    o = vl_power_policy((vl_pwr_in){true, true, true, false});
    CHECK(!o.softap_allowed, "USB configured with vehicle supply: SoftAP off (switchover budget)");
    o = vl_power_policy((vl_pwr_in){true, false, true, true});
    CHECK(o.softap_allowed && o.wifi_max_dbm == 10, "USB present + vehicle Ethernet PHY active: 10 dBm (budget M4)");
    o = vl_power_policy((vl_pwr_in){false, false, true, true});
    CHECK(o.wifi_max_dbm == 20, "no USB: PHY state does not limit TX");
    for (int m = 0; m < 16; m++) {
        o = vl_power_policy((vl_pwr_in){m & 1, (m >> 1) & 1, (m >> 2) & 1, (m >> 3) & 1});
        if ((m & 1) && (m >> 3 & 1)) CHECK(o.wifi_max_dbm <= 10, "USB + PHY active always <= 10 dBm");
        CHECK(o.reason && o.wifi_max_dbm <= 20 && o.wifi_max_dbm >= 10, "every input combination gives a bounded result");
        if (m & 1) CHECK(o.wifi_max_dbm <= 15, "USB present always caps TX at 15 dBm");
    }
}

static void activation(void) {
    vl_act a;
    // default and refusals
    memset(&a, 0, sizeof a);
    CHECK(!run(&a, 40, false, true, 0, 13000) && a.st == VL_ACT_OFF, "no request: off");
    CHECK(!run(&a, 40, true, false, 0, 13000) && a.fault == VL_ACTF_PROFILE, "no vehicle profile: refused");
    CHECK(!run(&a, 40, true, true, 0, 8000) && a.fault == VL_ACTF_PROT_LOW, "battery 8 V: refused");
    CHECK(!run(&a, 40, true, true, 0, 24000) && a.fault == VL_ACTF_PROT_HIGH, "24 V jump: refused");
    CHECK(!run(&a, 40, true, true, 12000, 13000) && a.fault == VL_ACTF_IDLE_HIGH, "pin 8 driven by vehicle/miswire: refused");
    CHECK(!run(&a, 40, true, true, -14000, 13000) && a.fault == VL_ACTF_IDLE_NEG, "pin 8 at -14 V: refused");
    // normal switch-on needs >= 50 ms of valid idle
    memset(&a, 0, sizeof a);
    bool o = step(&a, true, true, 0, 13000, 5, false);
    CHECK(!o && a.st == VL_ACT_ARMING, "first valid sample arms only");
    int n = 0;
    while (!(o = step(&a, true, true, 0, 13000, 5, false)) && n < 100) n++;
    CHECK(o && a.st == VL_ACT_ON && (n + 1) * 5 >= VL_ACT_IDLE_SETTLE_MS, "on after the full idle window");
    // idle glitch during arming restarts the window
    memset(&a, 0, sizeof a);
    run(&a, 6, true, true, 0, 13000);
    step(&a, true, true, 3000, 13000, 5, false);
    CHECK(a.st == VL_ACT_OFF && a.fault == VL_ACTF_IDLE_HIGH, "idle glitch during arming: back to off");
    // rises: good load
    o = run(&a, 2 + 12, true, true, 0, 13000);
    CHECK(o && a.st == VL_ACT_ON, "re-armed and on");
    o = run(&a, 200, true, true, 8000, 13000);
    CHECK(o && a.st == VL_ACT_ON && a.risen, "8 V on pin 8: stays on");
    // short while on latches after 2 samples, stays off, needs clear with request false
    CHECK(step(&a, true, true, 100, 13000, 5, false), "one low sample tolerated");
    CHECK(!step(&a, true, true, 100, 13000, 5, false) && a.st == VL_ACT_FAULT && a.fault == VL_ACTF_SHORT, "short latched");
    CHECK(!run(&a, 100, true, true, 0, 13000) && a.st == VL_ACT_FAULT, "latched: request alone does not re-enable");
    CHECK(!step(&a, true, true, 0, 13000, 5, true) && a.st == VL_ACT_FAULT, "clear with request still set: ignored");
    CHECK(!step(&a, false, true, 0, 13000, 5, true) && a.st == VL_ACT_OFF && a.fault == VL_ACTF_NONE, "clear with request false: re-armable");
    // no rise (pin 8 held below 5 V by a heavy load or open driver)
    memset(&a, 0, sizeof a);
    for (int i = 0; i < 100 && a.st != VL_ACT_ON; i++) step(&a, true, true, 0, 13000, 5, false);
    CHECK(a.st == VL_ACT_ON && a.t_ms == 0, "on before rise test");
    o = run(&a, 3, true, true, 4500, 13000);
    CHECK(o && !a.risen, "within the 20 ms rise time: still on");
    o = run(&a, 3, true, true, 4500, 13000);
    CHECK(!o && a.st == VL_ACT_FAULT && a.fault == VL_ACTF_NO_RISE, "no rise to 5 V in 20 ms: latched off");
    // rise test independent of the sample period (7 ms samples)
    memset(&a, 0, sizeof a);
    for (int i = 0; i < 9; i++) step(&a, true, true, 0, 13000, 7, false);
    CHECK(a.st == VL_ACT_ON, "7 ms sampling: on");
    for (int i = 0; i < 4; i++) step(&a, true, true, 1000, 13000, 7, false);
    CHECK(a.st == VL_ACT_FAULT && a.fault == VL_ACTF_NO_RISE, "7 ms sampling: no-rise latched (no exact-equality dependence)");
    // backdrive: pin 8 above PROT + 1.5 V while on (miswire to 24 V)
    memset(&a, 0, sizeof a);
    run(&a, 12, true, true, 0, 13000); run(&a, 2, true, true, 12000, 13000);
    CHECK(!step(&a, true, true, 24000, 13000, 5, false) && a.fault == VL_ACTF_BACKDRIVE, "backdrive latched");
    // overvoltage while on (24 V jump start during activation)
    memset(&a, 0, sizeof a);
    run(&a, 12, true, true, 0, 13000); run(&a, 2, true, true, 12000, 13000);
    CHECK(!step(&a, true, true, 12000, 24000, 5, false) && a.fault == VL_ACTF_OVERVOLT, "24 V while on: latched");
    // battery sag while on: off, not latched; recovers through a new idle window
    memset(&a, 0, sizeof a);
    run(&a, 12, true, true, 0, 13000); run(&a, 2, true, true, 12000, 13000);
    CHECK(!step(&a, true, true, 7000, 7000, 5, false) && a.st == VL_ACT_OFF && a.fault == VL_ACTF_PROT_LOW, "crank sag: off, not latched");
    CHECK(!step(&a, true, true, 0, 13000, 5, false) && a.st == VL_ACT_ARMING, "after the sag: arming again, not immediately on");
    CHECK(strcmp(vl_act_state_name(VL_ACT_FAULT), "fault") == 0 && strcmp(vl_act_fault_name(VL_ACTF_SHORT), "short") == 0, "names");
}

// Randomized invariants over 200k steps with adversarial readings.
static void fuzz(void) {
    vl_act a; memset(&a, 0, sizeof a);
    uint32_t r = 0xC0FFEEu;
    unsigned valid_idle_ms = 0; bool was_on = false, latched = false; long viol = 0, ons = 0;
    for (long i = 0; i < 200000; i++) {
        static int seg = 0, mode = 0; static bool req, prof; static int prot, pin8base;
        r ^= r << 13; r ^= r >> 17; r ^= r << 5;
        if (seg-- <= 0) {                      // piecewise-constant regimes of 1..40 samples
            seg = 1 + (int)(r % 40); mode = (int)(r >> 8 & 7);
            req = (r >> 11 & 7) != 0; prof = (r >> 14 & 7) != 0;
            prot = mode < 5 ? 11000 + (int)(r >> 17 & 4095) : (int)((r >> 5) % 30000) - 2000;
            pin8base = mode < 2 ? (int)(r >> 3 & 1023) : mode < 4 ? 9000 + (int)(r >> 3 & 2047) : (int)((r >> 7) % 40000) - 16000;
        }
        bool clr = (r >> 27 & 15) == 0;
        int pin8 = pin8base + (int)(r >> 29 & 3) * 100;
        unsigned dt = 1 + (r >> 24 & 7);
        vl_act_state before = a.st;
        bool idle_ok = req && prof && prot >= VL_ACT_PROT_MIN_MV && prot <= VL_ACT_PROT_MAX_MV && pin8 >= VL_ACT_IDLE_MIN_MV && pin8 <= VL_ACT_IDLE_MAX_MV;
        bool o = step(&a, req, prof, pin8, prot, dt, clr);
        if (o) ons++;
        if (o && (!req || !prof || prot > VL_ACT_PROT_MAX_MV || prot < VL_ACT_PROT_MIN_MV)) viol++;             // never on without the basics
        if (o && !was_on && before != VL_ACT_ARMING) viol++;                                                       // switch-on only from arming
        if (o && !was_on && valid_idle_ms + dt < VL_ACT_IDLE_SETTLE_MS) viol++;                                    // after a full valid idle window
        if (latched && o) viol++;                                                                                  // latched faults keep it off
        if (before == VL_ACT_FAULT && a.st != VL_ACT_FAULT && (req || !clr)) viol++;                               // release only by clear + no request
        latched = a.st == VL_ACT_FAULT;
        valid_idle_ms = (a.st == VL_ACT_ARMING && idle_ok) ? (before == VL_ACT_ARMING ? valid_idle_ms + dt : 0) : 0;
        was_on = o;
    }
    CHECK(viol == 0, "randomized invariants (200k steps)");
    CHECK(ons > 1000, "fuzz reaches the on state often enough to be meaningful");
    printf("fuzz: 200000 steps, %ld on-samples, %ld invariant violations\n", ons, viol);
}

int main(void) {
    power();
    activation();
    fuzz();
    printf("%s test_policy %d/%d\n", n_fail ? "FAIL" : "PASS", n_ok, n_ok + n_fail);
    return n_fail ? 1 : 0;
}
