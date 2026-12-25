// See sim_car.h. SIMULATION ONLY.
#include "sim_car.h"
#include <string.h>

const char SIM_VIN[18] = "SIMVCI0F11BENCH01";

static void push(sim_car *c, const vl_frame *f) {
    unsigned nt = (c->qt + 1) % SIM_Q;
    if (nt == c->qh) return;
    c->q[c->qt] = *f;
    c->qt = nt;
}
bool sim_pop(sim_car *c, vl_frame *f) {
    if (c->qh == c->qt) return false;
    *f = c->q[c->qh];
    c->qh = (c->qh + 1) % SIM_Q;
    return true;
}

static vl_tp_cfg ecu_cfg(const sim_car *c, uint8_t a) {
    if (c->kind == SIM_BMW) {
        vl_tp_cfg k = vl_tp_cfg_normal(0x600u + a, 0x6F1, false);
        k.tx_ea = 0xF1; k.rx_ea = a; k.pad = 0xFF;
        return k;
    }
    return vl_tp_cfg_normal(0x7E8u + a, 0x7E0u + a, false);
}

void sim_init(sim_car *c, sim_kind k) {
    memset(c, 0, sizeof *c);
    c->kind = k;
    static const uint8_t BMW[] = {0x10, 0x12, 0x40, 0x60};
    c->n = k == SIM_BMW ? 4 : 2;
    for (unsigned i = 0; i < c->n; i++) {
        sim_ecu *e = &c->e[i];
        e->addr = k == SIM_BMW ? BMW[i] : (uint8_t)i;
        vl_tp_cfg cfg = ecu_cfg(c, e->addr);
        vl_tp_init(&e->tp, &cfg, e->buf, sizeof e->buf);
    }
    if (k == SIM_BMW) {   // DME 0x12: two stored faults, answers 0x19 with "response pending" once
        sim_ecu *d = &c->e[1];
        const uint8_t a[4] = {0x80, 0x1C, 0x20, 0x2F}, b[4] = {0x48, 0x0A, 0x01, 0x08};
        memcpy(d->dtc[0], a, 4); memcpy(d->dtc[1], b, 4); d->ndtc = 2; d->pend_once = true;
    } else {              // engine: P0133 stored
        const uint8_t a[4] = {0x01, 0x33, 0, 0};
        memcpy(c->e[0].dtc[0], a, 4); c->e[0].ndtc = 1;
    }
}

// Build the response to one request. Returns its length (0 = no answer).
static size_t answer(sim_car *c, sim_ecu *e, const uint8_t *r, size_t n, uint8_t *o, bool functional) {
    if (!n) return 0;
    uint8_t sid = r[0];
    if (c->kind == SIM_BMW || sid >= 0x10) {
        if (sid == 0x3E && n >= 2) { if (r[1] & 0x80) return 0; o[0] = 0x7E; o[1] = 0x00; return 2; }
        if (functional) return 0;
        if (sid == 0x22 && n == 3 && r[1] == 0xF1 && r[2] == 0x90 && (e->addr == 0x40 || e->addr == 0x10)) {
            o[0] = 0x62; o[1] = 0xF1; o[2] = 0x90; memcpy(o + 3, SIM_VIN, 17); return 20;
        }
        if (sid == 0x22 && n == 3 && r[1] == 0xF1 && r[2] == 0x86) { o[0] = 0x62; o[1] = 0xF1; o[2] = 0x86; o[3] = 0x01; return 4; }
        if (sid == 0x22) { o[0] = 0x7F; o[1] = 0x22; o[2] = 0x31; return 3; }
        if (sid == 0x19 && n == 3 && r[1] == 0x02) {
            o[0] = 0x59; o[1] = 0x02; o[2] = 0xFF;
            for (unsigned i = 0; i < e->ndtc; i++) memcpy(o + 3 + 4 * i, e->dtc[i], 4);
            return 3 + 4 * e->ndtc;
        }
        if (sid == 0x14) { e->ndtc = 0; o[0] = 0x54; return 1; }
        if (sid == 0x10 && n == 2) { o[0] = 0x50; o[1] = r[1]; o[2] = 0x00; o[3] = 0x32; o[4] = 0x01; o[5] = 0xF4; return 6; }
        o[0] = 0x7F; o[1] = sid; o[2] = 0x11; return 3;
    }
    // OBD-II
    if (sid == 0x01 && n >= 2) {
        o[0] = 0x41; o[1] = r[1];
        switch (r[1]) {
        case 0x00: o[2] = 0xBE; o[3] = 0x3F; o[4] = 0xA8; o[5] = 0x13; return 6;
        case 0x0C: if (e->addr) return 0; o[2] = 0x1A; o[3] = 0xF8; return 4;
        case 0x05: if (e->addr) return 0; o[2] = 0x7B; return 3;
        case 0x0D: if (e->addr) return 0; o[2] = 0x00; return 3;
        case 0x42: if (e->addr) return 0; o[2] = 0x36; o[3] = 0xB0; return 4;
        case 0x0F: if (e->addr) return 0; o[2] = 0x46; return 3;
        case 0x11: if (e->addr) return 0; o[2] = 0x20; return 3;
        default: return 0;
        }
    }
    if (e->addr) return 0;   // only the engine ECU answers the rest
    if (sid == 0x03) { o[0] = 0x43; o[1] = (uint8_t)e->ndtc; for (unsigned i = 0; i < e->ndtc; i++) { o[2 + 2 * i] = e->dtc[i][0]; o[3 + 2 * i] = e->dtc[i][1]; } return 2 + 2 * e->ndtc; }
    if (sid == 0x07) { o[0] = 0x47; o[1] = 0; return 2; }
    if (sid == 0x04) { e->ndtc = 0; o[0] = 0x44; return 1; }
    if (sid == 0x09 && n >= 2 && r[1] == 0x02) { o[0] = 0x49; o[1] = 0x02; o[2] = 0x01; memcpy(o + 3, SIM_VIN, 17); return 20; }
    return 0;
}

static void reply(sim_car *c, sim_ecu *e, uint64_t now) {
    uint8_t o[64];
    const uint8_t *r = e->buf;
    size_t n = e->tp.len;
    if (c->kind == SIM_BMW && n >= 1 && r[0] == 0x19 && e->pend_once) {
        e->pend_once = false;
        uint8_t p[3] = {0x7F, 0x19, 0x78};
        e->pn = n < sizeof e->preq ? n : sizeof e->preq;
        memcpy(e->preq, r, e->pn);
        vl_tp_send(&e->tp, p, 3, now);
        vl_frame f;
        while (vl_tp_poll(&e->tp, now, &f)) push(c, &f);
        e->due = now + 1500; e->has_due = true;
        return;
    }
    size_t k = answer(c, e, r, n, o, false);
    vl_tp_reset(&e->tp);
    if (k) vl_tp_send(&e->tp, o, k, now);
}

void sim_rx(sim_car *c, const vl_frame *f, uint64_t now) {
    c->seen++;
    if (c->mute) return;
    // functional requests: single frames only
    bool fun = (c->kind == SIM_BMW && f->id == 0x6F1 && f->len >= 3 && f->data[0] == 0xDF) || (c->kind == SIM_OBD && f->id == 0x7DF);
    if (fun) {
        unsigned o = c->kind == SIM_BMW ? 1 : 0;
        unsigned len = f->data[o] & 0x0F;
        if ((f->data[o] >> 4) != 0 || !len) return;
        for (unsigned i = 0; i < c->n; i++) {
            uint8_t out[64];
            size_t k = answer(c, &c->e[i], &f->data[o + 1], len, out, c->kind == SIM_BMW);
            if (!k) continue;
            vl_tp_reset(&c->e[i].tp);
            vl_tp_send(&c->e[i].tp, out, k, now);
        }
        return;
    }
    for (unsigned i = 0; i < c->n; i++) {
        sim_ecu *e = &c->e[i];
        if (e->tp.st == VL_TP_RX_DONE || e->tp.st == VL_TP_TX_DONE) vl_tp_reset(&e->tp);
        if (vl_tp_rx(&e->tp, f, now) && vl_tp_done(&e->tp)) reply(c, e, now);
    }
}

void sim_step(sim_car *c, uint64_t now) {
    for (unsigned i = 0; i < c->n; i++) {
        sim_ecu *e = &c->e[i];
        if (e->has_due && now >= e->due) {
            e->has_due = false;
            uint8_t o[64];
            size_t k = answer(c, e, e->preq, e->pn, o, false);
            vl_tp_reset(&e->tp);
            if (k) vl_tp_send(&e->tp, o, k, now);
        }
        vl_frame f;
        while (vl_tp_poll(&e->tp, now, &f)) push(c, &f);
        if (e->tp.st == VL_TP_TX_DONE) vl_tp_reset(&e->tp);
    }
}

bool sim_k_init(sim_car *c) { c->k_awake = true; return true; }
void sim_k_rx(sim_car *c, const uint8_t *b, size_t n) {
    // echo (single-wire bus) then answer an ISO 14230 / 9141 OBD request with an engine response
    for (size_t i = 0; i < n && c->kn < sizeof c->kout; i++) c->kout[c->kn++] = b[i];
    if (!c->k_awake || n < 5 || c->mute) return;
    const uint8_t *d = b + 3;
    size_t dn = n - 4;
    uint8_t r[16];
    size_t rn = 0;
    if (dn == 2 && d[0] == 0x01 && d[1] == 0x0C) { r[0] = 0x41; r[1] = 0x0C; r[2] = 0x1A; r[3] = 0xF8; rn = 4; }
    else if (dn == 2 && d[0] == 0x01 && d[1] == 0x00) { r[0] = 0x41; r[1] = 0x00; r[2] = 0xBE; r[3] = 0x3F; r[4] = 0xA8; r[5] = 0x13; rn = 6; }
    else return;
    uint8_t fr[24];
    size_t o = 0;
    if (b[0] == 0x68) { fr[o++] = 0x48; fr[o++] = 0x6B; fr[o++] = 0x11; }
    else { fr[o++] = (uint8_t)(0x80 | rn); fr[o++] = 0xF1; fr[o++] = 0x11; }
    memcpy(fr + o, r, rn); o += rn;
    uint8_t cs = 0;
    for (size_t i = 0; i < o; i++) cs = (uint8_t)(cs + fr[i]);
    fr[o++] = cs;
    for (size_t i = 0; i < o && c->kn < sizeof c->kout; i++) c->kout[c->kn++] = fr[i];
}
size_t sim_k_take(sim_car *c, uint8_t *b, size_t cap) {
    size_t n = c->kn < cap ? c->kn : cap;
    memcpy(b, c->kout, n);
    memmove(c->kout, c->kout + n, c->kn - n);
    c->kn -= n;
    return n;
}
