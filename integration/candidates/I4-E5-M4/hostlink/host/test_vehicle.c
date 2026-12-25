// Host tests for the hostlink-0.4.0 vehicle-link core. SIMULATION ONLY (host/sim_car.c is a synthetic vehicle).
// Built with ASan/UBSan by host/build.sh. Mutation runs: build with -DMUT=<n> (host/mutate.sh) and expect failures.
#include "../core/vl_bridge.h"
#include "../core/vl_isotp.h"
#include "../core/vl_profile.h"
#include "../core/vl_session.h"
#include "../core/vl_uds.h"
#include "../core/vl_vehicle.h"
#include "sim_car.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int pass, fail;
#define CHECK(c, ...) do { if (c) pass++; else { fail++; printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint32_t rng = 0x12345678;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

// ---------------- ISO-TP ----------------
static bool tp_pair(vl_tp_cfg a, vl_tp_cfg b, size_t len, unsigned *frames) {
    static uint8_t ba[VL_TP_MAX], bb[VL_TP_MAX], msg[VL_TP_MAX];
    vl_tp A, B;
    vl_tp_init(&A, &a, ba, sizeof ba);
    vl_tp_init(&B, &b, bb, sizeof bb);
    for (size_t i = 0; i < len; i++) msg[i] = (uint8_t)(i * 7 + 3);
    if (!vl_tp_send(&A, msg, len, 0)) return false;
    *frames = 0;
    for (uint64_t t = 0; t < 20000; t++) {
        vl_frame f;
        while (vl_tp_poll(&A, t, &f)) { (*frames)++; vl_tp_rx(&B, &f, t); }
        while (vl_tp_poll(&B, t, &f)) vl_tp_rx(&A, &f, t);
        if (vl_tp_done(&B)) return B.len == len && !memcmp(bb, msg, len);
        if (A.st == VL_TP_ERR || B.st == VL_TP_ERR) return false;
    }
    return false;
}

static void t_isotp(void) {
    static const size_t L[] = {1, 6, 7, 8, 13, 62, 100, 255, 1000, 4095};
    for (unsigned i = 0; i < sizeof L / sizeof L[0]; i++) {
        unsigned fr;
        vl_tp_cfg a = vl_tp_cfg_normal(0x7E0, 0x7E8, false), b = vl_tp_cfg_normal(0x7E8, 0x7E0, false);
        CHECK(tp_pair(a, b, L[i], &fr), "classic %zu", L[i]);
        size_t expect = L[i] <= 7 ? 1 : 1 + (L[i] - 6 + 6) / 7;
        CHECK(fr == expect, "classic %zu frames %u expect %zu", L[i], fr, expect);
        b.bs = 3; b.stmin_ms = 2;
        CHECK(tp_pair(a, b, L[i], &fr), "bs/stmin %zu", L[i]);
        vl_tp_cfg x = vl_tp_cfg_bmw(0x12), y = vl_tp_cfg_normal(0x612, 0x6F1, false);
        y.tx_ea = 0xF1; y.rx_ea = 0x12;
        CHECK(tp_pair(x, y, L[i], &fr), "bmw ext %zu", L[i]);
        CHECK(tp_pair(y, x, L[i], &fr), "bmw ext reply %zu", L[i]);
        vl_tp_cfg f1 = a, f2 = b;
        f1.fd = true; f1.fd_len = 64; f2.fd = true; f2.fd_len = 64;
        CHECK(tp_pair(f1, f2, L[i], &fr), "fd %zu", L[i]);
        if (L[i] <= 62) CHECK(fr == 1, "fd escape SF %zu frames %u", L[i], fr);
    }
    // frame-level details
    uint8_t buf[64];
    vl_tp t;
    vl_tp_cfg c = vl_tp_cfg_bmw(0x40);
    vl_tp_init(&t, &c, buf, sizeof buf);
    const uint8_t req[3] = {0x22, 0xF1, 0x90};
    vl_tp_send(&t, req, 3, 0);
    vl_frame f;
    CHECK(vl_tp_poll(&t, 0, &f) && f.id == 0x6F1 && f.len == 8 && f.data[0] == 0x40 && f.data[1] == 0x03 && f.data[2] == 0x22 && f.data[7] == 0xFF,
          "bmw SF layout");
    // errors
    vl_tp_cfg ca = vl_tp_cfg_normal(1, 2, false);
    uint8_t big[100] = {0};
    vl_tp_init(&t, &ca, buf, sizeof buf);
    CHECK(!vl_tp_send(&t, big, 100, 0) && t.err == VL_TPE_TOO_LONG, "too long for buffer");
    vl_tp_init(&t, &ca, buf, sizeof buf);
    vl_tp_send(&t, big, 20, 0);
    vl_tp_poll(&t, 0, &f);
    CHECK(!vl_tp_poll(&t, 1001, &f) && t.st == VL_TP_ERR && t.err == VL_TPE_TIMEOUT_BS, "N_Bs timeout");
    vl_tp_init(&t, &ca, buf, sizeof buf);
    vl_tp_send(&t, big, 20, 0); vl_tp_poll(&t, 0, &f);
    vl_frame fc = {.id = 2, .len = 8, .data = {0x32, 0, 0}};
    vl_tp_rx(&t, &fc, 1);
    CHECK(t.st == VL_TP_ERR && t.err == VL_TPE_OVERFLOW, "FC overflow");
    vl_tp_init(&t, &ca, buf, sizeof buf);
    vl_tp_send(&t, big, 20, 0); vl_tp_poll(&t, 0, &f);
    fc.data[0] = 0x31;
    for (int i = 0; i < 11; i++) vl_tp_rx(&t, &fc, (uint64_t)i);
    CHECK(t.st == VL_TP_ERR && t.err == VL_TPE_WFT_OVRN, "FC wait overrun");
    vl_tp_init(&t, &ca, buf, sizeof buf);
    vl_frame ff = {.id = 2, .len = 8, .data = {0x10, 20, 1, 2, 3, 4, 5, 6}};
    vl_tp_rx(&t, &ff, 0);
    CHECK(t.st == VL_TP_RX_CF && vl_tp_poll(&t, 0, &f) && f.data[0] == 0x30, "FF -> FC");
    vl_frame cf = {.id = 2, .len = 8, .data = {0x22}};
    vl_tp_rx(&t, &cf, 1);
    CHECK(t.st == VL_TP_ERR && t.err == VL_TPE_BAD_SN, "wrong SN");
    vl_tp_init(&t, &ca, buf, sizeof buf);
    vl_tp_rx(&t, &ff, 0); vl_tp_poll(&t, 0, &f);
    CHECK(!vl_tp_poll(&t, 1001, &f) && t.err == VL_TPE_TIMEOUT_CR, "N_Cr timeout");
    vl_frame other = {.id = 3, .len = 8, .data = {0x02, 1, 2}};
    vl_tp_init(&t, &ca, buf, sizeof buf);
    CHECK(!vl_tp_rx(&t, &other, 0) && t.st == VL_TP_IDLE, "other id ignored");
    // fuzz: random frames never crash and never overrun (ASan)
    static uint8_t fb[VL_TP_MAX];
    for (int k = 0; k < 4; k++) {
        vl_tp_cfg z = vl_tp_cfg_normal(0x10, 0x20, false);
        if (k & 1) { z.tx_ea = 0x55; z.rx_ea = 0x66; }
        if (k & 2) { z.fd = true; z.fd_len = 64; }
        vl_tp_init(&t, &z, k == 3 ? fb : buf, k == 3 ? sizeof fb : sizeof buf);
        for (int i = 0; i < 50000; i++) {
            vl_frame r = {.id = 0x20, .len = (uint8_t)(rnd() % 65)};
            if (!vl_fd_len_valid(r.len)) r.len = 8;
            for (int j = 0; j < 64; j++) r.data[j] = (uint8_t)rnd();
            if (k & 1) r.data[0] = 0x66;
            vl_tp_rx(&t, &r, (uint64_t)i);
            vl_frame o;
            while (vl_tp_poll(&t, (uint64_t)i, &o)) {}
            if (t.st == VL_TP_RX_DONE || t.st == VL_TP_ERR) vl_tp_reset(&t);
        }
        CHECK(1, "fuzz %d", k);
    }
}

// ---------------- policy ----------------
static void t_policy(void) {
    int read = 0, maint = 0, blocked = 0;
    for (int s = 0; s < 256; s++) {
        uint8_t r[4] = {(uint8_t)s, 0x01, 0xF1, 0x90};
        vl_svc_class c = vl_svc_classify(r, s == 0x22 ? 3 : s == 0x10 || s == 0x3E ? 2 : 1);
        read += c == VL_SVC_READ; maint += c == VL_SVC_MAINT; blocked += c == VL_SVC_BLOCKED;
    }
    CHECK(read == 12 && maint == 2 && blocked == 242, "class counts read %d maint %d blocked %d", read, maint, blocked);
    static const uint8_t must_block[][3] = {{0x10, 0x02}, {0x10, 0x40}, {0x11, 0x01}, {0x27, 0x01}, {0x28, 0x03}, {0x2E, 0xF1}, {0x2F, 0x00},
                                            {0x31, 0x01}, {0x34, 0x00}, {0x36, 0x01}, {0x37}, {0x3D, 0x00}, {0x85, 0x02}, {0x87, 0x01},
                                            {0x23, 0x44}, {0x29, 0x01}, {0x08, 0x01}, {0x3E, 0x01}};
    for (unsigned i = 0; i < sizeof must_block / sizeof must_block[0]; i++)
        CHECK(vl_svc_classify(must_block[i], 2) == VL_SVC_BLOCKED, "must block %02X %02X", must_block[i][0], must_block[i][1]);
    const uint8_t ok1[] = {0x10, 0x03}, ok2[] = {0x10, 0x81}, ok3[] = {0x3E, 0x80}, ok4[] = {0x19, 0x02, 0x0C}, ok5[] = {0x22, 0xF1, 0x90, 0xF1, 0x86};
    CHECK(vl_svc_classify(ok1, 2) == VL_SVC_READ && vl_svc_classify(ok2, 2) == VL_SVC_READ && vl_svc_classify(ok3, 2) == VL_SVC_READ, "sessions/tester present");
    CHECK(vl_svc_classify(ok4, 3) == VL_SVC_READ && vl_svc_classify(ok5, 5) == VL_SVC_READ, "read dtc/did");
    const uint8_t odd[] = {0x22, 0xF1}, clr[] = {0x14, 0xFF, 0xFF, 0xFF}, o4[] = {0x04};
    CHECK(vl_svc_classify(odd, 2) == VL_SVC_BLOCKED, "malformed 22");
    CHECK(vl_svc_classify(clr, 4) == VL_SVC_MAINT && vl_svc_classify(o4, 1) == VL_SVC_MAINT, "clear = maint");
    CHECK(vl_svc_classify(NULL, 0) == VL_SVC_BLOCKED, "empty");
    char d[7];
    vl_dtc_obd(0x01, 0x33, d); CHECK(!strcmp(d, "P0133"), "dtc obd %s", d);
    vl_dtc_obd(0xC1, 0x00, d); CHECK(!strcmp(d, "U0100"), "dtc obd U %s", d);
    uint8_t h[8];
    CHECK(vl_hex_parse("22 F1 90", h, 8) == 3 && h[1] == 0xF1, "hex parse");
    CHECK(vl_hex_parse("2", h, 8) < 0 && vl_hex_parse("2G", h, 8) < 0, "hex reject");
}

// ---------------- profiles ----------------
static int32_t id_mv_for(uint32_t rid, double vbat, double rerr, double adc_err) {
    double r = 10000.0 / (rid * (1 + rerr) + 110000.0);
    return (int32_t)(vbat * r * 1000.0 * (1 + adc_err));
}
static void t_profile(void) {
    static const vl_pf all[] = {VL_PF_BENCH, VL_PF_BMW_F, VL_PF_X181, VL_PF_GENERIC, VL_PF_TESLA_ETH, VL_PF_TAHOE};
    int bad = 0, n = 0;
    for (unsigned i = 0; i < 6; i++) {
        uint32_t R = vl_profile_get(all[i])->rid_ohm;
        for (double vb = 9.0; vb <= 16.01; vb += 0.25)
            for (double re = -0.01; re <= 0.011; re += 0.01)
                for (double ae = -0.04; ae <= 0.041; ae += 0.02)
                    for (int dd = 500; dd <= 900; dd += 200) {
                        int32_t prot = (int32_t)(vb * 1000) - dd;
                        vl_pf p = vl_profile_classify(id_mv_for(R, vb, re, ae), prot, NULL);
                        n++;
                        if (p != all[i]) bad++;
                    }
    }
    CHECK(bad == 0, "classification errors %d of %d (R 1 %%, ADC 4 %%, diode 0.5-0.9 V, 9-16 V)", bad, n);
    CHECK(vl_profile_classify(0, 12000, NULL) == VL_PF_NONE, "open ID");
    CHECK(vl_profile_classify((int32_t)(12700 * 10.0 / 110.0), 12000, NULL) == VL_PF_NONE, "shorted ID (KEY_IN = BAT) is not BENCH");
    CHECK(vl_profile_classify(600, 3000, NULL) == VL_PF_NONE, "no supply");
    // between two codes -> none
    double mid = sqrt(10000.0 / (91000 + 110000.0) * 10000.0 / (160000 + 110000.0));
    CHECK(vl_profile_classify((int32_t)(12.7 * mid * 1000), 12000, NULL) == VL_PF_NONE, "between codes");
    vl_pf_track tr = {0};
    CHECK(vl_pf_step(&tr, VL_PF_BMW_F, 100) == VL_PF_NONE && vl_pf_step(&tr, VL_PF_BMW_F, 100) == VL_PF_NONE &&
          vl_pf_step(&tr, VL_PF_BMW_F, 100) == VL_PF_NONE && vl_pf_step(&tr, VL_PF_BMW_F, 100) == VL_PF_BMW_F, "debounce 300 ms");
    CHECK(vl_pf_step(&tr, VL_PF_NONE, 100) == VL_PF_BMW_F && vl_pf_step(&tr, VL_PF_NONE, 100) == VL_PF_BMW_F, "one glitch tolerated");
    CHECK(vl_pf_step(&tr, VL_PF_NONE, 100) == VL_PF_NONE, "drop after 200 ms");
    CHECK(vl_pf_step(&tr, VL_PF_X181, 100) == VL_PF_NONE && vl_pf_step(&tr, VL_PF_X181, 300) == VL_PF_X181, "re-acquire other");
}

// ---------------- bridge ----------------
static size_t mkframe(uint8_t *f, const uint8_t *dst, const uint8_t *src, uint16_t et) {
    memset(f, 0, 64);
    memcpy(f, dst, 6); memcpy(f + 6, src, 6); f[12] = (uint8_t)(et >> 8); f[13] = (uint8_t)et;
    return 64;
}
static void t_bridge(void) {
    vl_bridge b;
    vl_br_init(&b);
    const uint8_t L[6] = {0x02, 0, 0, 0, 0, 1}, PC[6] = {0x10, 1, 2, 3, 4, 5}, CAR[6] = {0x00, 0x1A, 0x37, 1, 2, 3}, BC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    memcpy(b.local_mac[VL_BP_USB], L, 6);
    uint8_t f[64];
    size_t n = mkframe(f, BC, PC, 0x0800);
    CHECK(vl_br_decide(&b, VL_BP_USB, f, n, 0) == VL_BM(VL_BP_LOCAL), "inactive: host -> box only");
    n = mkframe(f, BC, CAR, 0x0800);
    CHECK(vl_br_decide(&b, VL_BP_CAR, f, n, 0) == 0, "inactive: car dropped");
    vl_br_set(&b, true, VL_BP_USB, 0);
    n = mkframe(f, BC, PC, 0x0800);
    CHECK(vl_br_decide(&b, VL_BP_USB, f, n, 1) == (VL_BM(VL_BP_CAR) | VL_BM(VL_BP_LOCAL)), "broadcast from PC");
    n = mkframe(f, PC, CAR, 0x0800);
    CHECK(vl_br_decide(&b, VL_BP_CAR, f, n, 2) == VL_BM(VL_BP_USB), "car -> learned PC");
    n = mkframe(f, CAR, PC, 0x0800);
    CHECK(vl_br_decide(&b, VL_BP_USB, f, n, 3) == VL_BM(VL_BP_CAR), "PC -> learned car");
    n = mkframe(f, L, PC, 0x0800);
    CHECK(vl_br_decide(&b, VL_BP_USB, f, n, 4) == VL_BM(VL_BP_LOCAL), "PC -> box");
    n = mkframe(f, L, CAR, 0x0806);
    CHECK(vl_br_decide(&b, VL_BP_CAR, f, n, 5) == VL_BM(VL_BP_LOCAL), "car -> box (ARP reply)");
    n = mkframe(f, CAR, PC, 0x88CC);
    CHECK(vl_br_decide(&b, VL_BP_USB, f, n, 6) == 0, "LLDP not bridged");
    n = mkframe(f, BC, L, 0x0800);
    CHECK(vl_br_decide(&b, VL_BP_CAR, f, n, 7) == 0 && b.drop_loop == 1, "own MAC from outside = loop");
    n = mkframe(f, BC, BC, 0x0800);
    CHECK(vl_br_decide(&b, VL_BP_USB, f, n, 8) == 0, "group source");
    CHECK(vl_br_decide(&b, VL_BP_USB, f, 10, 8) == 0 && vl_br_decide(&b, VL_BP_USB, f, 2000, 8) == 0, "length guard");
    n = mkframe(f, CAR, PC, 0x0800);
    CHECK(vl_br_decide(&b, VL_BP_WIFI, f, n, 9) == VL_BM(VL_BP_LOCAL), "other host link not bridged");
    n = mkframe(f, PC, CAR, 0x0800);
    CHECK(vl_br_decide(&b, VL_BP_CAR, f, n, 9 + VL_BR_AGE_MS + 5) == VL_BM(VL_BP_USB), "aged entry -> flood to host");
    const uint64_t T = 400000;
    n = mkframe(f, BC, PC, 0x0800); vl_br_decide(&b, VL_BP_USB, f, n, T);
    n = mkframe(f, BC, CAR, 0x0800); vl_br_decide(&b, VL_BP_CAR, f, n, T);
    n = mkframe(f, CAR, L, 0x0800);
    CHECK(vl_br_local_out(&b, VL_BP_USB, f, n, T + 1) == VL_BM(VL_BP_CAR), "box -> learned car");
    n = mkframe(f, BC, L, 0x0806);
    CHECK(vl_br_local_out(&b, VL_BP_USB, f, n, T + 1) == (VL_BM(VL_BP_USB) | VL_BM(VL_BP_CAR)), "box broadcast both sides");
    n = mkframe(f, PC, L, 0x0800);
    CHECK(vl_br_local_out(&b, VL_BP_USB, f, n, T + 1) == VL_BM(VL_BP_USB), "box -> PC");
    n = mkframe(f, BC, L, 0x88CC);
    CHECK(vl_br_local_out(&b, VL_BP_USB, f, n, T + 1) == VL_BM(VL_BP_USB), "box non-IP stays on host");
    CHECK(vl_br_local_out(&b, VL_BP_WIFI, f, n, 10) == VL_BM(VL_BP_WIFI), "other netif unaffected");
    vl_br_set(&b, false, VL_BP_USB, 0);
    n = mkframe(f, BC, L, 0x0800);
    CHECK(vl_br_local_out(&b, VL_BP_USB, f, n, 10) == VL_BM(VL_BP_USB), "inactive: box -> host only");
    n = mkframe(f, PC, CAR, 0x0800);
    CHECK(vl_br_decide(&b, VL_BP_CAR, f, n, 10) == 0, "deactivated");
    // fuzz
    for (int i = 0; i < 100000; i++) {
        uint8_t r[80];
        for (int j = 0; j < 80; j++) r[j] = (uint8_t)rnd();
        vl_br_set(&b, rnd() & 1, (rnd() & 1) ? VL_BP_USB : VL_BP_WIFI, 0);
        uint32_t m = vl_br_decide(&b, (vl_bport)(rnd() % 3), r, rnd() % 80, (uint64_t)i);
        if (!b.active) CHECK((m & VL_BM(VL_BP_CAR)) == 0 && !(m & VL_BM(VL_BP_USB)) && !(m & VL_BM(VL_BP_WIFI)), "inactive never forwards");
    }
}

// ---------------- rig: vehicle core + simulated car ----------------
typedef struct { vl_veh v; sim_car car; uint64_t t; int k_init_at; bool can_b; } rig;
static bool p_can(void *ctx, uint8_t ch, const vl_frame *f) { rig *r = ctx; if (ch == 0 || r->can_b) sim_rx(&r->car, f, r->t); return true; }
static bool p_k(void *ctx, const uint8_t *b, size_t n) { rig *r = ctx; sim_k_rx(&r->car, b, n); return true; }
static bool p_kinit(void *ctx, uint8_t kind, uint8_t addr) { (void)kind; (void)addr; rig *r = ctx; r->k_init_at = (int)r->t + 400; return sim_k_init(&r->car); }
static void rig_init(rig *r, sim_kind k, vl_pf pf, uint8_t accept) {
    memset(r, 0, sizeof *r);
    sim_init(&r->car, k);
    vl_vplat p = {p_can, p_k, p_kinit, r};
    vl_veh_init(&r->v, &p, accept);
    r->k_init_at = -1;
    r->v.s.prot_mv = 11900;
    r->v.s.pwr_car = true;
    r->v.s.id_mv = pf == VL_PF_NONE ? 0 : id_mv_for(vl_profile_get(pf)->rid_ohm, 12.6, 0, 0);
    r->v.s.usb_mounted = true; r->v.s.usb_present = true;
}
// battery and ID move together (the ID divider hangs on the same BAT pin)
static void batt_set(rig *r, int32_t prot_mv) {
    double vb = (prot_mv + 700) / 1000.0;
    r->v.s.prot_mv = prot_mv;
    if (r->v.s.id_mv) r->v.s.id_mv = id_mv_for(vl_profile_get(r->v.pf ? r->v.pf : VL_PF_BMW_F)->rid_ohm, vb, 0, 0);
}
static void run(rig *r, unsigned ms) {
    for (unsigned i = 0; i < ms; i++) {
        r->t++;
        sim_step(&r->car, r->t);
        vl_frame f;
        while (sim_pop(&r->car, &f)) vl_veh_can_rx(&r->v, 0, &f);
        uint8_t kb[64];
        size_t kn = sim_k_take(&r->car, kb, sizeof kb);
        if (kn) vl_veh_k_rx(&r->v, kb, kn);
        if (r->k_init_at >= 0 && (int)r->t >= r->k_init_at) { r->k_init_at = -1; vl_veh_k_init_done(&r->v, true); }
        if (r->t % 10 == 0) vl_veh_step(&r->v, r->t, 10);
    }
}
static char out[16384];
static size_t olen;
static int api(rig *r, const char *m, const char *path, const char *body) {
    return vl_veh_api(&r->v, m, path, body, body ? strlen(body) : 0, 0, out, sizeof out, &olen);
}
static bool has(const char *s) { out[olen < sizeof out ? olen : sizeof out - 1] = 0; return strstr(out, s) != NULL; }

static void t_session(void) {
    rig r;
    // gate matrix: acceptance level x profile x mode
    static const vl_pf pfs[] = {VL_PF_BENCH, VL_PF_BMW_F, VL_PF_X181, VL_PF_GENERIC, VL_PF_TESLA_ETH, VL_PF_TAHOE};
    static const char *const modes[] = {"listen", "diag", "elm327", "slcan", "enet"};
    int started = 0;
    for (unsigned a = 0; a <= 2; a++)
        for (unsigned p = 0; p < 6; p++)
            for (unsigned m = 0; m < 5; m++)
                for (int unlock = 0; unlock <= 1; unlock++) {
                    rig_init(&r, SIM_BMW, pfs[p], (uint8_t)a);
                    r.v.bench_unlocked = unlock;
                    run(&r, 400);
                    char body[160];
                    snprintf(body, sizeof body, "{\"mode\":\"%s\",\"port\":\"usb\",\"confirm\":true}", modes[m]);
                    int st = api(&r, "POST", "/api/vehicle/session", body);
                    const vl_profile *P = vl_profile_get(pfs[p]);
                    uint8_t mb = vl_mode_parse(modes[m]);
                    uint8_t need = (mb == VL_M_LISTEN || mb == VL_M_SLCAN) ? 1 : 2;
                    bool expect = (P->modes & mb) && (P->vehicle ? a >= need : unlock);
                    CHECK((st == 200) == expect, "gate a=%u %s %s unlock=%d -> %d %s", a, P->key, modes[m], unlock, st, out);
                    if (st == 200) {
                        started++;
                        run(&r, 50);
                        const vl_hw *h = &r.v.hw;
                        bool tx = mb == VL_M_DIAG || mb == VL_M_ELM || (mb == VL_M_SLCAN && P->raw_tx);
                        CHECK(h->inhibit == !tx && h->wd_kick == tx, "inhibit/wd %s %s", P->key, modes[m]);
                        CHECK(h->phy_reset_n == (mb == VL_M_ENET) && h->bridge == (mb == VL_M_ENET), "phy/bridge %s %s", P->key, modes[m]);
                        CHECK(h->act_request == (mb == VL_M_ENET && P->act8), "act request %s %s", P->key, modes[m]);
                        CHECK(h->raw_tx == (mb == VL_M_SLCAN && P->raw_tx), "raw tx %s", P->key);
                        CHECK(!h->kline || (P->kline && tx), "kline %s", P->key);
                    }
                }
    CHECK(started > 20, "sessions started %d", started);
    // confirmation required
    rig_init(&r, SIM_BMW, VL_PF_BMW_F, 2); run(&r, 400);
    CHECK(api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"enet\",\"port\":\"usb\"}") == 409 && has("confirmation_required"), "enet needs confirm");
    CHECK(api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"diag\"}") == 200, "diag no confirm");
    // lease: present 4 s after each renew, then 10 s grace -> stop 14 s after the last renew
    run(&r, 13000); CHECK(r.v.sess.active, "lease holds 13 s");
    api(&r, "POST", "/api/vehicle/renew", "{}");
    run(&r, 13500); CHECK(r.v.sess.active, "renewed");
    run(&r, 600); CHECK(!r.v.sess.active && !strcmp(r.v.sess.stop_reason, "client_gone"), "lease expiry %s", r.v.sess.stop_reason);
    CHECK(r.v.hw.inhibit && r.v.hw.stb_a && !r.v.hw.phy_reset_n, "safe after stop");
    // battery
    rig_init(&r, SIM_BMW, VL_PF_BMW_F, 2); run(&r, 400);
    api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"diag\"}");
    batt_set(&r, 8800); run(&r, 400); CHECK(r.v.sess.active, "sag < 500 ms tolerated");
    run(&r, 200); CHECK(!r.v.sess.active && !strcmp(r.v.sess.stop_reason, "battery_low"), "battery low stop");
    batt_set(&r, 11900); api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"diag\"}");
    batt_set(&r, 16500); run(&r, 20); CHECK(!r.v.sess.active && !strcmp(r.v.sess.stop_reason, "overvoltage"), "overvoltage stop");
    batt_set(&r, 9500); run(&r, 400); CHECK(api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"diag\"}") == 409 && has("battery_out_of_range"), "start needs 10 V");
    batt_set(&r, 10500); run(&r, 400);
    CHECK(api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"enet\",\"port\":\"usb\",\"confirm\":true}") == 409 && has("battery_low_for_enet"), "enet needs 11 V");
    // adapter pulled
    batt_set(&r, 11900); run(&r, 400); api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"diag\"}");
    r.v.s.id_mv = 0; run(&r, 250); CHECK(!r.v.sess.active && !strcmp(r.v.sess.stop_reason, "adapter_changed"), "adapter change");
    // ENET over Wi-Fi needs a client; stop when the host link goes away
    rig_init(&r, SIM_BMW, VL_PF_BMW_F, 2); run(&r, 400);
    CHECK(api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"enet\",\"port\":\"wifi\",\"confirm\":true}") == 409 && has("no_wifi_client"), "wifi enet no client");
    r.v.s.wifi_clients = 1;
    CHECK(api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"enet\",\"port\":\"wifi\",\"confirm\":true}") == 200, "wifi enet");
    r.v.s.pin8_mv = 0; run(&r, 60);
    CHECK(r.v.act.st == VL_ACT_ON && r.v.act_drive, "pin 8 driven in ENET (%s)", vl_act_state_name(r.v.act.st));
    r.v.s.pin8_mv = 11000; run(&r, 100);
    CHECK(r.v.br.active && r.v.br.host == VL_BP_WIFI, "bridge on wifi");
    r.v.s.wifi_clients = 0; run(&r, 9000); CHECK(r.v.sess.active, "wifi gone < 10 s");
    run(&r, 1100); CHECK(!r.v.sess.active && !strcmp(r.v.sess.stop_reason, "host_link_down"), "wifi gone stop");
    CHECK(!r.v.act_drive && !r.v.br.active, "pin 8 off + bridge off after stop");
    // activation short -> session stops
    rig_init(&r, SIM_BMW, VL_PF_BMW_F, 2); run(&r, 400);
    api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"enet\",\"port\":\"usb\",\"confirm\":true}");
    run(&r, 100); r.v.s.pin8_mv = 11000; run(&r, 100);
    r.v.s.pin8_mv = 300; run(&r, 60);
    CHECK(!r.v.sess.active && !strcmp(r.v.sess.stop_reason, "activation_fault"), "activation short stops ENET (%s)", r.v.sess.stop_reason);
    CHECK(api(&r, "POST", "/api/vehicle/act/clear", "{}") == 200 && r.v.act.st == VL_ACT_OFF, "clear activation fault");
    // bus-off stops a TX session
    rig_init(&r, SIM_BMW, VL_PF_BMW_F, 2); run(&r, 400);
    api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"diag\"}");
    r.v.s.bus_off[0] = true; run(&r, 20);
    CHECK(!r.v.sess.active && !strcmp(r.v.sess.stop_reason, "can_bus_off"), "bus off");
    // no profile -> state stays safe, every mode refused
    rig_init(&r, SIM_BMW, VL_PF_NONE, 2); run(&r, 400);
    CHECK(api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"listen\"}") == 409 && has("no_adapter"), "no adapter");
    CHECK(api(&r, "GET", "/api/vehicle", NULL) == 200 && has("\"key\":\"none\"") && has("\"inhibit\":true"), "state json");

    // the transmit gate itself (last line of defence below every engine)
    rig_init(&r, SIM_BMW, VL_PF_BMW_F, 2); run(&r, 400);
    vl_frame gf = {.id = 0x6F1, .len = 8, .data = {0x40, 0x02, 0x3E, 0x00}};
    uint32_t seen0 = r.car.seen;
    CHECK(!r.v.io.can_tx(r.v.io.u, 0, &gf) && r.car.seen == seen0, "gate: no session -> refused, nothing on the bus");
    api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"listen\"}"); run(&r, 20);
    CHECK(!r.v.io.can_tx(r.v.io.u, 0, &gf) && r.car.seen == seen0, "gate: listen session -> refused");
    api(&r, "POST", "/api/vehicle/stop", "{}");
    api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"diag\"}"); run(&r, 20);
    CHECK(!r.v.io.can_tx(r.v.io.u, 1, &gf), "gate: diag on CAN A -> CAN B refused");
    vl_frame bad = gf; bad.len = 9;
    CHECK(!r.v.io.can_tx(r.v.io.u, 0, &bad), "gate: invalid classic length refused");
    CHECK(r.v.io.can_tx(r.v.io.u, 0, &gf) && r.car.seen == seen0 + 1, "gate: diag session on CAN A -> sent");
    r.v.s.prot_mv = 16500; run(&r, 20);
    CHECK(!r.v.io.can_tx(r.v.io.u, 0, &gf), "gate: closed again after the supervisor stopped the session");
    CHECK(!r.v.io.k_tx(r.v.io.u, (const uint8_t *)"x", 1), "gate: K-line refused without a K session");

    // randomized invariants
    rig_init(&r, SIM_BMW, VL_PF_BMW_F, 2);
    static const char *const bodies[] = {"{\"mode\":\"listen\"}", "{\"mode\":\"diag\"}", "{\"mode\":\"elm327\",\"confirm\":true}",
                                         "{\"mode\":\"slcan\",\"confirm\":true}", "{\"mode\":\"enet\",\"port\":\"usb\",\"confirm\":true}",
                                         "{\"mode\":\"enet\",\"port\":\"wifi\",\"confirm\":true}"};
    static const vl_pf rp[] = {VL_PF_NONE, VL_PF_BENCH, VL_PF_BMW_F, VL_PF_GENERIC, VL_PF_TESLA_ETH, VL_PF_X181};
    int viol = 0, vk[16] = {0};
    bool dirty = false;
    uint64_t dirty_at = 0;
    for (int i = 0; i < 200000; i++) {
        uint32_t x = rnd();
        switch (x % 16) {
        case 0: api(&r, "POST", "/api/vehicle/session", bodies[rnd() % 6]); break;
        case 1: api(&r, "POST", "/api/vehicle/stop", "{}"); break;
        case 2: r.v.s.prot_mv = (int32_t)(rnd() % 18000); break;
        case 3: { vl_pf p = rp[rnd() % 6]; r.v.s.id_mv = p ? id_mv_for(vl_profile_get(p)->rid_ohm, 12.6, 0, 0) : (int32_t)(rnd() % 1200); } break;
        case 4: r.v.s.pwr_car = rnd() % 4; break;
        case 5: r.v.s.wifi_clients = rnd() % 2; r.v.s.usb_mounted = rnd() % 2; break;
        case 6: r.v.s.pin8_mv = (int32_t)(rnd() % 16000) - 1000; break;
        case 7: r.v.accept = (uint8_t)(rnd() % 3); break;
        case 8: r.v.bench_unlocked = rnd() % 2; break;
        case 9: r.v.s.bus_off[0] = (rnd() % 8) == 0; break;
        case 10: api(&r, "POST", "/api/vehicle/renew", "{}"); break;
        default: run(&r, 1 + rnd() % 40); break;
        }
        // a sensor/config change is only applied by the next supervisor step: check invariants once a step has run
        if ((x % 16) >= 2 && (x % 16) <= 9) { dirty_at = r.v.now; dirty = true; continue; }
        if (dirty && r.v.now == dirty_at) continue;
        dirty = false;
        const vl_hw *h = &r.v.hw;
        const vl_profile *P = vl_profile_get(r.v.sess.pf);
        bool act = r.v.sess.active;
        if (!h->inhibit && !(act && (r.v.sess.req.mode == VL_M_DIAG || r.v.sess.req.mode == VL_M_ELM || (r.v.sess.req.mode == VL_M_SLCAN && P->raw_tx)))) { viol++; vk[1]++; }
        if (!h->inhibit && P->vehicle && r.v.accept < 2 && r.v.sess.req.mode != VL_M_SLCAN) { viol++; vk[2]++; }
        if (h->raw_tx && P->vehicle) { viol++; vk[3]++; }
        if (r.v.act_drive && !(act && r.v.sess.req.mode == VL_M_ENET && P->act8)) { viol++; vk[4]++; }
        if (h->bridge && !(act && r.v.sess.req.mode == VL_M_ENET && P->eth)) { viol++; vk[5]++; }
        if (h->phy_reset_n && !h->bridge) { viol++; vk[6]++; }
        if (act && r.v.s.prot_mv > VL_S_STOP_HIGH_MV) { viol++; vk[7]++; }
        if (!h->k_block && !(act && P->kline && !h->inhibit)) { viol++; vk[8]++; }
        if (!act && (!h->inhibit || !h->k_block || !h->stb_a || !h->stb_b || h->phy_reset_n || h->bridge)) { viol++; vk[9]++; }
    }
    CHECK(viol == 0, "random invariant violations %d (by rule: %d %d %d %d %d %d %d %d %d)", viol, vk[1], vk[2], vk[3], vk[4], vk[5], vk[6], vk[7], vk[8], vk[9]);
}

static void t_sleep(void) {
    vl_sleep s = {0};
    vl_sleep_in in = {.now = 0, .pwr_car = true, .prot_mv = 11900, .idle_ms = VL_SLEEP_IDLE_MS};
    in.now = 299999; CHECK(!vl_sleep_step(&s, &in), "awake before idle");
    in.now = 300000; CHECK(vl_sleep_step(&s, &in) && !strcmp(vl_sleep_step(&s, &in), "vehicle_idle"), "idle sleep");
    in.last_can_rx = 200000; CHECK(!vl_sleep_step(&s, &in), "CAN activity keeps awake");
    in.session = true; in.now = 900000; CHECK(!vl_sleep_step(&s, &in), "never during a session");
    in.session = false; in.usb_present = true; CHECK(!vl_sleep_step(&s, &in), "never with USB");
    in.usb_present = false; in.prot_mv = 12900; CHECK(!vl_sleep_step(&s, &in), "charging keeps awake");
    in.prot_mv = 11000; in.last_can_rx = in.now; in.wifi_clients = 0;
    CHECK(!vl_sleep_step(&s, &in), "battery low, not yet 2 min");
    in.now += VL_SLEEP_BATT_MS; CHECK(vl_sleep_step(&s, &in) && !strcmp(vl_sleep_step(&s, &in), "battery_protect"), "battery protect");
    in.wifi_clients = 1; CHECK(!vl_sleep_step(&s, &in), "phone connected: stay");
    vl_sleep s2 = {0};
    vl_sleep_in p = {.now = 3000, .pwr_car = true, .prot_mv = 11900, .idle_ms = VL_SLEEP_PROBE_MS};
    CHECK(vl_sleep_step(&s2, &p) != NULL, "probe wake goes back quickly");
}

static void t_diag(void) {
    rig r;
    rig_init(&r, SIM_BMW, VL_PF_BMW_F, 2); run(&r, 400);
    CHECK(api(&r, "POST", "/api/vehicle/job", "{\"kind\":\"vin\"}") == 409 && has("start_a_diag_session_first"), "job needs session");
    CHECK(api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"diag\"}") == 200, "diag session");
    CHECK(api(&r, "POST", "/api/vehicle/job", "{\"kind\":\"vin\"}") == 200, "vin job");
    run(&r, 300);
    CHECK(r.v.job.st == VL_JS_DONE && !strcmp(r.v.job.vin, SIM_VIN), "BMW VIN %s %s", vl_job_state_name(r.v.job.st), r.v.job.vin);
    api(&r, "POST", "/api/vehicle/job", "{\"kind\":\"scan\"}");
    run(&r, 1300);
    CHECK(r.v.job.st == VL_JS_DONE && r.v.job.nfound == 4, "scan found %u", r.v.job.nfound);
    api(&r, "GET", "/api/vehicle/job", NULL);
    CHECK(has("\"text\":\"10,12,40,60\""), "scan list text (bug found from the e2e screenshot) %s", out);
    api(&r, "POST", "/api/vehicle/job", "{\"kind\":\"dtc\"}");
    for (int i = 0; i < 80 && r.v.job.st == VL_JS_RUN; i++) { run(&r, 100); api(&r, "POST", "/api/vehicle/renew", "{}"); }
    CHECK(r.v.job.st == VL_JS_DONE && r.v.job.ndtc == 2, "dtc (multi-frame, 0x78 pending) n=%u", r.v.job.ndtc);
    api(&r, "GET", "/api/vehicle/job", NULL);
    CHECK(has("801C20/2F") && has("480A01/08"), "dtc text");
    CHECK(api(&r, "POST", "/api/vehicle/job", "{\"kind\":\"clear\",\"ecu\":\"12\"}") == 409 && has("confirmation_required"), "clear needs confirm");
    CHECK(api(&r, "POST", "/api/vehicle/job", "{\"kind\":\"clear\",\"ecu\":\"12\",\"confirm\":true}") == 200, "clear");
    run(&r, 200);
    CHECK(r.car.e[1].ndtc == 0, "fault memory cleared in sim");
    static const char *const blocked[] = {"2EF19001", "2701", "310101FF", "1002", "1101", "3400", "2803", "8502", "23001000"};
    for (unsigned i = 0; i < sizeof blocked / sizeof blocked[0]; i++) {
        char b[96];
        snprintf(b, sizeof b, "{\"kind\":\"read\",\"ecu\":\"12\",\"arg\":\"%s\",\"confirm\":true}", blocked[i]);
        uint32_t seen = r.car.seen;
        CHECK(api(&r, "POST", "/api/vehicle/job", b) == 409 && has("blocked"), "blocked %s", blocked[i]);
        run(&r, 50);
        CHECK(r.car.seen == seen, "blocked request never reached the bus (%s)", blocked[i]);
    }
    CHECK(api(&r, "POST", "/api/vehicle/job", "{\"kind\":\"read\",\"ecu\":\"12\",\"arg\":\"22F186\"}") == 200, "read F186");
    run(&r, 200);
    api(&r, "GET", "/api/vehicle/job", NULL);
    CHECK(has("62F18601"), "F186 answer");
    r.car.mute = true;
    api(&r, "POST", "/api/vehicle/job", "{\"kind\":\"read\",\"ecu\":\"12\",\"arg\":\"22F186\"}");
    run(&r, 1200);
    api(&r, "GET", "/api/vehicle/job", NULL);
    CHECK(r.v.job.st == VL_JS_DONE && has("no response"), "timeout recorded");
    // stopping the session aborts a running job
    r.car.mute = false;
    api(&r, "POST", "/api/vehicle/job", "{\"kind\":\"scan\"}");
    api(&r, "POST", "/api/vehicle/stop", "{}");
    run(&r, 20);
    CHECK(r.v.job.st == VL_JS_FAIL, "stop aborts job");
    // generic OBD-II
    rig_init(&r, SIM_OBD, VL_PF_GENERIC, 2); run(&r, 400);
    api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"diag\"}");
    api(&r, "POST", "/api/vehicle/job", "{\"kind\":\"obd_live\"}");
    run(&r, 500);
    api(&r, "GET", "/api/vehicle/job", NULL);
    CHECK(has("engine speed 1726 rpm") && has("coolant 83 C") && has("module voltage 14.000 V"), "obd live %s", out);
    api(&r, "POST", "/api/vehicle/job", "{\"kind\":\"obd_dtc\"}");
    run(&r, 300);
    api(&r, "GET", "/api/vehicle/job", NULL);
    CHECK(has("stored: P0133") && has("pending: none"), "obd dtc");
    api(&r, "POST", "/api/vehicle/job", "{\"kind\":\"vin\"}");
    run(&r, 300);
    CHECK(!strcmp(r.v.job.vin, SIM_VIN), "OBD VIN (multi-frame 09 02)");
    api(&r, "POST", "/api/vehicle/job", "{\"kind\":\"scan\"}");
    run(&r, 1300);
    CHECK(r.v.job.nfound == 2, "obd scan %u", r.v.job.nfound);
    CHECK(api(&r, "POST", "/api/vehicle/job", "{\"kind\":\"obd_clear\"}") == 409, "obd clear needs confirm");
    // read-only profile: X181 has no diagnosis
    rig_init(&r, SIM_BMW, VL_PF_X181, 2); run(&r, 400);
    CHECK(api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"diag\"}") == 409 && has("mode_not_in_profile"), "x181 no diag");
}

static void elm(rig *r, const char *cmd, unsigned wait) {
    vl_veh_elm_in(&r->v, cmd, strlen(cmd));
    run(r, wait);
    olen = vl_veh_elm_out(&r->v, out, sizeof out - 1);
    out[olen] = 0;
}
static void t_elm(void) {
    rig r;
    rig_init(&r, SIM_OBD, VL_PF_GENERIC, 2); run(&r, 400);
    r.v.s.elm_client = true;
    CHECK(api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"elm327\",\"confirm\":true}") == 200, "elm session");
    run(&r, 20);
    elm(&r, "ATZ\r", 20); CHECK(has("ELM327 v1.5") && has(">"), "ATZ [%s]", out);
    elm(&r, "ATE0\r", 20); CHECK(has("OK"), "ATE0");
    elm(&r, "ATSP6\r", 20); CHECK(has("OK"), "ATSP6");
    elm(&r, "010C\r", 300); CHECK(has("41 0C 1A F8") && !has("NO DATA"), "010C [%s]", out);
    elm(&r, "0100\r", 300); CHECK(has("41 00 BE 3F A8 13") && strstr(strstr(out, "41 00") + 1, "41 00"), "functional: two ECUs answer [%s]", out);
    elm(&r, "ATH1\r", 20);
    elm(&r, "010C\r", 300); CHECK(has("7E8 04 41 0C 1A F8"), "headers on [%s]", out);
    elm(&r, "ATH0\r", 20);
    elm(&r, "0902\r", 300); CHECK(has("014") && has("0: 49 02 01 53 49 4D") && has("2:"), "multi-frame VIN [%s]", out);
    elm(&r, "ATS0\r", 20);
    elm(&r, "0105\r", 300); CHECK(has("41057B"), "spaces off [%s]", out);
    elm(&r, "ATS1\r", 20);
    elm(&r, "04\r", 300); CHECK(has("ERR POLICY"), "clear blocked without allow_maint");
    elm(&r, "2EF19000\r", 300); CHECK(has("ERR POLICY"), "write blocked");
    elm(&r, "1002\r", 300); CHECK(has("ERR POLICY"), "programming session blocked");
    elm(&r, "ATSH123\r", 20);
    elm(&r, "010C\r", 300); CHECK(has("ERR POLICY"), "non-diagnostic header blocked [%s]", out);
    elm(&r, "ATSH7E0\r", 20);
    elm(&r, "010C\r", 300); CHECK(has("41 0C 1A F8"), "physical header");
    r.car.mute = true;
    elm(&r, "010C\r", 400); CHECK(has("NO DATA"), "no data");
    r.car.mute = false;
    elm(&r, "ATRV\r", 20); CHECK(has("12.6V"), "ATRV [%s]", out);
    elm(&r, "ATDPN\r", 20); CHECK(has("6"), "ATDPN");
    elm(&r, "ATXYZ\r", 20); CHECK(has("?"), "unknown AT");
    elm(&r, "ATCAF0\r", 20);
    elm(&r, "02010C\r", 300); CHECK(has("41 0C 1A F8") || has("04 41 0C"), "CAF0 raw SF [%s]", out);
    elm(&r, "102001\r", 300); CHECK(has("ERR POLICY"), "CAF0 FF blocked");
    elm(&r, "ATCAF1\r", 20);
    elm(&r, "ATSP5\r", 20); CHECK(has("OK"), "ATSP5 (K-line in generic profile)");
    elm(&r, "010C\r", 1200); CHECK(has("BUS INIT: ...OK") && has("41 0C 1A F8"), "K-line fast init + answer [%s]", out);
    elm(&r, "010C\r", 600); CHECK(has("41 0C 1A F8") && !has("BUS INIT"), "K-line second request [%s]", out);
    elm(&r, "ATMA\r", 50); elm(&r, "x", 20); CHECK(has("STOPPED"), "monitor stop");
    // allow_maint session
    api(&r, "POST", "/api/vehicle/stop", "{}");
    api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"elm327\",\"confirm\":true,\"allow_maint\":true}");
    run(&r, 20);
    elm(&r, "ATE0\r", 20);
    elm(&r, "04\r", 300); CHECK(has("44"), "clear with allow_maint [%s]", out);
    // BMW D-CAN with extended addressing
    rig_init(&r, SIM_BMW, VL_PF_BMW_F, 2); run(&r, 400);
    r.v.s.elm_client = true;
    api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"elm327\",\"confirm\":true}");
    run(&r, 20);
    elm(&r, "ATE0\r", 20); elm(&r, "ATSH6F1\r", 20); elm(&r, "ATCEA40\r", 20);
    elm(&r, "22F190\r", 400); CHECK(has("62 F1 90 53 49 4D") || has("014"), "BMW VIN via ELM ext addressing [%s]", out);
    elm(&r, "ATSP3\r", 20); CHECK(has("?"), "no K-line on BMW adapter");
    // client disconnect ends the session
    r.v.s.elm_client = false; run(&r, 14100);   // last API renew counts 4 s, then 10 s grace
    CHECK(!r.v.sess.active, "elm client gone");
    // first client may take up to 2 min (browser -> app switch on a phone)
    api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"elm327\",\"confirm\":true}");
    run(&r, 100000); CHECK(r.v.sess.active, "waiting for first ELM client");
    r.v.s.elm_client = true; run(&r, 30000); r.v.s.elm_client = false; run(&r, 9000);
    CHECK(r.v.sess.active, "grace after disconnect");
    run(&r, 1200); CHECK(!r.v.sess.active, "first-client grace does not return after a client left");
    api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"elm327\",\"confirm\":true}");
    run(&r, 130500); CHECK(!r.v.sess.active, "no client within 2 min");
}

static void t_slcan(void) {
    rig r;
    rig_init(&r, SIM_BMW, VL_PF_BMW_F, 1); run(&r, 400);
    r.v.s.slcan_client = true;
    CHECK(api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"slcan\"}") == 200, "slcan listen at level 1");
    run(&r, 20);
    CHECK(r.v.hw.inhibit && r.v.hw.can_a == 1, "listen-only hardware");
    vl_veh_slcan_in(&r.v, "S6\rO\r", 5);
    vl_frame f = {.id = 0x612, .len = 8, .data = {0xF1, 0x03, 0x62, 0xF1, 0x86, 0x01, 0xFF, 0xFF}};
    vl_veh_can_rx(&r.v, 0, &f);
    vl_frame g = {.id = 0x18DAF110, .ext = true, .fd = true, .brs = true, .len = 12, .data = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}};
    vl_veh_can_rx(&r.v, 0, &g);
    vl_veh_slcan_in(&r.v, "t7DF80201000000000000\r", 22);
    olen = vl_veh_slcan_out(&r.v, out, sizeof out - 1); out[olen] = 0;
    CHECK(has("\r\rt6128F10362F18601FFFF\rB18DAF1109") && has("\a"), "slcan rx format + tx refused [%s]", out);
    CHECK(r.car.seen == 0, "nothing transmitted on vehicle");
    vl_veh_slcan_in(&r.v, "S5\r", 3);
    // bench fixture with unlock: raw TX allowed
    rig_init(&r, SIM_OBD, VL_PF_BENCH, 0); run(&r, 400);
    r.v.bench_unlocked = true; r.v.s.slcan_client = true;
    CHECK(api(&r, "POST", "/api/vehicle/session", "{\"mode\":\"slcan\",\"confirm\":true}") == 200, "bench slcan");
    run(&r, 20);
    vl_veh_slcan_in(&r.v, "S6\rO\rt7DF80201000000000000\r", 27);
    run(&r, 10);
    olen = vl_veh_slcan_out(&r.v, out, sizeof out - 1); out[olen] = 0;
    CHECK(has("z\r") && r.car.seen == 1, "bench raw tx [%s] seen %u", out, r.car.seen);
    CHECK(has("t7E8"), "bench rx answer");
}

int main(void) {
    t_isotp();
    t_policy();
    t_profile();
    t_bridge();
    t_session();
    t_sleep();
    t_diag();
    t_elm();
    t_slcan();
    printf("test_vehicle: %d passed, %d failed\n", pass, fail);
    return fail ? 1 : 0;
}
