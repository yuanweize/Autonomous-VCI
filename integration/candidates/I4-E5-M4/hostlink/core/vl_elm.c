// See vl_elm.h. Response formats follow the ELM327 data sheet (headers off/on, CAN auto-formatting, multi-frame
// "014 / 0: / 1:" layout). This is a compatible subset, not a clone of the ELM327 firmware.
#include "vl_elm.h"
#include "vl_uds.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define ELM_ID "ELM327 v1.5"

static void out(vl_elm *e, const char *s) {
    for (; *s; s++) {
        if (e->olen + 2 >= sizeof e->out) return;   // overflow: drop (the TCP side drains continuously)
        e->out[e->olen++] = *s;
        if (*s == '\r' && e->lf) e->out[e->olen++] = '\n';
    }
}
static void prompt(vl_elm *e) { out(e, "\r>"); }

static void defaults(vl_elm *e) {
    e->echo = true; e->lf = false; e->spaces = true; e->headers = false; e->caf = true; e->monitor = false;
    e->proto = 0; e->hdr = 0; e->cea = -1; e->ta = 0xF1; e->cra = 0; e->cp = 0x18; e->timeout_ms = 200;
    e->busy = false; e->k_ready = false; e->k_init_pending = false; e->kecho = 0; e->krxn = 0;
}

void vl_elm_init(vl_elm *e, const vl_vio *io, uint8_t ch, bool kline_ok, bool allow_maint) {
    memset(e, 0, sizeof *e);
    e->io = *io; e->ch = ch; e->kline_ok = kline_ok; e->allow_maint = allow_maint;
    defaults(e);
}

size_t vl_elm_take(vl_elm *e, char *dst, size_t cap) {
    size_t n = e->olen < cap ? e->olen : cap;
    memcpy(dst, e->out, n);
    memmove(e->out, e->out + n, e->olen - n);
    e->olen -= n;
    return n;
}

static bool is_can(const vl_elm *e) { return e->proto == 0 || (e->proto >= 6 && e->proto <= 9); }
static bool ext29(const vl_elm *e) { return e->proto == 7 || e->proto == 9; }
static uint32_t tx_header(const vl_elm *e) {
    if (e->hdr) return e->hdr;
    return ext29(e) ? 0x18DB33F1u : 0x7DFu;
}
static bool header_allowed(const vl_elm *e, uint32_t h) {
    if (ext29(e)) return (h & 0xFFFF0000u) == 0x18DA0000u || (h & 0xFFFF0000u) == 0x18DB0000u;
    return h >= 0x600 && h <= 0x7FF;
}
// Does a received frame answer the current request? Returns the request id to use for flow control.
static bool rx_match(const vl_elm *e, const vl_frame *f, uint32_t *fc_id) {
    uint32_t h = tx_header(e);
    if (f->ext != ext29(e)) return false;
    if (e->cra) { *fc_id = ext29(e) ? ((f->id & 0xFFFF0000u) | ((f->id & 0xFF) << 8) | ((f->id >> 8) & 0xFF)) : h; return f->id == e->cra; }
    if (ext29(e)) {
        if ((f->id & 0xFFFFFF00u) != (0x18DA0000u | ((uint32_t)e->ta << 8)) ) return false;
        *fc_id = 0x18DA0000u | ((f->id & 0xFF) << 8) | e->ta;
        return true;
    }
    if (e->cea >= 0) { *fc_id = h; return f->id == 0x600u + (uint32_t)e->cea && f->len && f->data[0] == e->ta; }
    if (h == 0x7DF) { if (f->id >= 0x7E8 && f->id <= 0x7EF) { *fc_id = f->id - 8; return true; } return false; }
    *fc_id = h;
    return f->id == h + 8;
}

static void hexbyte(vl_elm *e, uint8_t b, bool first) {
    char s[4];
    snprintf(s, sizeof s, (e->spaces && !first) ? " %02X" : "%02X", b);
    out(e, s);
}
static void print_frame(vl_elm *e, const vl_frame *f) {
    char s[12];
    snprintf(s, sizeof s, f->ext ? "%08X" : "%03X", (unsigned)f->id);
    out(e, s);
    for (int i = 0; i < f->len; i++) hexbyte(e, f->data[i], false);   // a space follows the identifier when ATS1
    out(e, "\r");
}
static void print_msg(vl_elm *e, const uint8_t *m, size_t n) {
    if (n <= 7) {
        for (size_t i = 0; i < n; i++) hexbyte(e, m[i], i == 0);
        out(e, "\r");
        return;
    }
    char s[16];
    snprintf(s, sizeof s, "%03X\r", (unsigned)(n & 0xFFF));
    out(e, s);
    size_t i = 0;
    for (unsigned line = 0; i < n; line++) {
        snprintf(s, sizeof s, "%X:", line & 0xF);
        out(e, s);
        size_t k = line == 0 ? 6 : 7;
        for (size_t j = 0; j < k && i < n; j++, i++) { if (e->spaces) out(e, " "); char b[3]; snprintf(b, sizeof b, "%02X", m[i]); out(e, b); }
        out(e, "\r");
    }
}

static void finish(vl_elm *e) {
    if (!e->got) out(e, "NO DATA\r");
    e->busy = false;
    for (int i = 0; i < VL_ELM_RESP; i++) e->rsp[i].used = false;
    prompt(e);
}

static int policy(vl_elm *e, const uint8_t *req, size_t n) {
    vl_svc_class c = vl_svc_classify(req, n);
    if (c == VL_SVC_READ || (c == VL_SVC_MAINT && e->allow_maint)) return 0;
    e->n_blocked++;
    return -1;
}

static void k_send_msg(vl_elm *e, const uint8_t *d, size_t n, uint64_t now) {
    uint8_t fr[72];
    size_t o = 0;
    if (e->proto == 3) { fr[o++] = 0x68; fr[o++] = 0x6A; fr[o++] = e->ta; }
    else { fr[o++] = (uint8_t)(0xC0 | (n & 0x3F)); fr[o++] = 0x33; fr[o++] = e->ta; }
    memcpy(fr + o, d, n); o += n;
    uint8_t cs = 0;
    for (size_t i = 0; i < o; i++) cs = (uint8_t)(cs + fr[i]);
    fr[o++] = cs;
    if (!e->io.k_tx(e->io.u, fr, o)) { out(e, "BUS ERROR\r"); e->busy = false; prompt(e); return; }
    e->kecho = (uint8_t)o; e->krxn = 0; e->busy = true; e->got = 0; e->deadline = now + 300; e->k_last = now;
}

static void request(vl_elm *e, const char *line, uint64_t now) {
    uint8_t d[64];
    char hex[96];
    size_t hn = 0;
    for (const char *p = line; *p; p++) if (*p != ' ') hex[hn++] = *p;
    hex[hn] = 0;
    uint8_t want = 0;
    if (hn % 2) { if (!isxdigit((unsigned char)hex[hn - 1])) { out(e, "?\r"); prompt(e); return; } want = (uint8_t)(hex[hn - 1] <= '9' ? hex[hn - 1] - '0' : (toupper((unsigned char)hex[hn - 1]) - 'A' + 10)); hex[--hn] = 0; }
    int n = vl_hex_parse(hex, d, sizeof d);
    if (n <= 0) { out(e, "?\r"); prompt(e); return; }
    e->n_req++;
    const uint8_t *payload = d;
    size_t pl = (size_t)n;
    if (!e->caf) {   // raw mode: first byte is the PCI; only single frames can be policy-checked
        if ((d[0] >> 4) != 0 || (d[0] & 0x0F) == 0 || (size_t)(d[0] & 0x0F) + 1 > (size_t)n) { e->n_blocked++; out(e, "ERR POLICY\r"); prompt(e); return; }
        payload = d + 1; pl = d[0] & 0x0F;
    }
    if (policy(e, payload, pl)) { out(e, "ERR POLICY\r"); prompt(e); return; }
    e->want = want; e->got = 0;
    if (!is_can(e)) {
        if (!e->kline_ok) { out(e, "NO DATA\r"); prompt(e); return; }
        if (!e->k_ready) {
            memcpy(e->kq, payload, pl); e->kqlen = (uint8_t)pl;
            out(e, "BUS INIT: ...");
            if (!e->io.k_init(e->io.u, e->proto == 5 ? 1 : 2, 0x33)) { out(e, "ERROR\r"); prompt(e); return; }
            e->k_init_pending = true; e->busy = true; e->deadline = now + 4000;
            return;
        }
        k_send_msg(e, payload, pl, now);
        return;
    }
    uint32_t h = tx_header(e);
    if (!header_allowed(e, h)) { e->n_blocked++; out(e, "ERR POLICY\r"); prompt(e); return; }
    if (!e->caf) {
        vl_frame f;
        memset(&f, 0, sizeof f);
        f.id = h; f.ext = ext29(e);
        size_t o = 0;
        if (e->cea >= 0) f.data[o++] = (uint8_t)e->cea;
        if (o + (size_t)n > 8) { out(e, "?\r"); prompt(e); return; }
        memcpy(f.data + o, d, (size_t)n);
        f.len = (uint8_t)(o + (size_t)n);
        if (!e->io.can_tx(e->io.u, e->ch, &f)) { out(e, "CAN ERROR\r"); prompt(e); return; }
    } else {
        if (pl > (e->cea >= 0 ? 6u : 7u)) { out(e, "?\r"); prompt(e); return; }  // multi-frame requests: not used by OBD apps
        vl_tp_cfg c = vl_tp_cfg_normal(h, 0, ext29(e));
        c.tx_ea = e->cea; c.pad = 0xCC; if (e->cea >= 0) c.pad = 0xFF;
        vl_tp_init(&e->txp, &c, e->txbuf, sizeof e->txbuf);
        if (!vl_tp_send(&e->txp, payload, pl, now)) { out(e, "?\r"); prompt(e); return; }
        vl_frame f;
        if (vl_tp_poll(&e->txp, now, &f) && !e->io.can_tx(e->io.u, e->ch, &f)) { out(e, "CAN ERROR\r"); prompt(e); return; }
    }
    e->busy = true; e->deadline = now + e->timeout_ms; e->last_rx = now;
}

static unsigned hexval(const char *s, int n) {
    unsigned v = 0;
    for (int i = 0; i < n && s[i]; i++) { int c = toupper((unsigned char)s[i]); v = v * 16 + (unsigned)(c <= '9' ? c - '0' : c - 'A' + 10); }
    return v;
}
static bool allhex(const char *s, size_t n) {
    if (strlen(s) != n) return false;
    for (size_t i = 0; i < n; i++) if (!isxdigit((unsigned char)s[i])) return false;
    return true;
}

static const char *proto_name(uint8_t p) {
    switch (p) {
    case 3: return "ISO 9141-2"; case 4: return "ISO 14230-4 (KWP 5BAUD)"; case 5: return "ISO 14230-4 (KWP FAST)";
    case 7: return "ISO 15765-4 (CAN 29/500)"; case 8: return "ISO 15765-4 (CAN 11/250)"; case 9: return "ISO 15765-4 (CAN 29/250)";
    default: return "ISO 15765-4 (CAN 11/500)";
    }
}

static void at(vl_elm *e, const char *c) {
    // c is upper case without spaces, after "AT"
    char s[48];
    if (!strcmp(c, "Z")) { defaults(e); out(e, "\r\r" ELM_ID "\r"); prompt(e); return; }
    if (!strcmp(c, "WS")) { defaults(e); out(e, "\r\r" ELM_ID "\r"); prompt(e); return; }
    if (!strcmp(c, "D")) { bool m = e->allow_maint; defaults(e); e->allow_maint = m; out(e, "OK\r"); prompt(e); return; }
    if (!strcmp(c, "I")) { out(e, ELM_ID "\r"); prompt(e); return; }
    if (!strcmp(c, "@1")) { out(e, "Autonomous-VCI (ELM327 compatible subset)\r"); prompt(e); return; }
    if (!strcmp(c, "RV")) {
        int32_t mv = e->io.battery_mv(e->io.u);
        snprintf(s, sizeof s, "%d.%dV\r", (int)(mv / 1000), (int)((mv % 1000) / 100));
        out(e, s); prompt(e); return;
    }
    if (!strcmp(c, "DP")) { snprintf(s, sizeof s, "%s%s\r", e->proto == 0 ? "AUTO, " : "", proto_name(e->proto)); out(e, s); prompt(e); return; }
    if (!strcmp(c, "DPN")) { snprintf(s, sizeof s, "%s%X\r", e->proto == 0 ? "A" : "", e->proto == 0 ? 6 : e->proto); out(e, s); prompt(e); return; }
    if (!strcmp(c, "MA")) { e->monitor = true; return; }
    if (!strcmp(c, "PC")) { e->k_ready = false; out(e, "OK\r"); prompt(e); return; }
    struct { const char *k; bool *v; } flags[] = {{"E", &e->echo}, {"L", &e->lf}, {"S", &e->spaces}, {"H", &e->headers}, {"CAF", &e->caf}};
    for (unsigned i = 0; i < sizeof flags / sizeof flags[0]; i++) {
        size_t kl = strlen(flags[i].k);
        if (!strncmp(c, flags[i].k, kl) && (c[kl] == '0' || c[kl] == '1') && !c[kl + 1]) { *flags[i].v = c[kl] == '1'; out(e, "OK\r"); prompt(e); return; }
    }
    if (!strncmp(c, "SPA", 3) || !strncmp(c, "TPA", 3) || !strncmp(c, "SP", 2) || !strncmp(c, "TP", 2)) {
        const char *a = c + (c[2] == 'A' ? 3 : 2);
        if (strlen(a) == 1 && isxdigit((unsigned char)a[0])) {
            uint8_t p = (uint8_t)hexval(a, 1);
            if (p == 0 || (p >= 6 && p <= 9) || ((p >= 3 && p <= 5) && e->kline_ok)) { e->proto = p; e->k_ready = false; out(e, "OK\r"); prompt(e); return; }
        }
        out(e, "?\r"); prompt(e); return;
    }
    if (!strncmp(c, "SH", 2)) {
        const char *a = c + 2;
        if (allhex(a, 3)) { e->hdr = hexval(a, 3); out(e, "OK\r"); prompt(e); return; }
        if (allhex(a, 6)) { e->hdr = ((uint32_t)e->cp << 24) | hexval(a, 6); out(e, "OK\r"); prompt(e); return; }
        if (allhex(a, 8)) { e->hdr = hexval(a, 8); out(e, "OK\r"); prompt(e); return; }
        out(e, "?\r"); prompt(e); return;
    }
    if (!strncmp(c, "CRA", 3)) {
        const char *a = c + 3;
        if (!*a) { e->cra = 0; out(e, "OK\r"); prompt(e); return; }
        if (allhex(a, 3) || allhex(a, 8)) { e->cra = hexval(a, (int)strlen(a)); out(e, "OK\r"); prompt(e); return; }
        out(e, "?\r"); prompt(e); return;
    }
    if (!strncmp(c, "CEA", 3)) {
        const char *a = c + 3;
        if (!*a) { e->cea = -1; out(e, "OK\r"); prompt(e); return; }
        if (allhex(a, 2)) { e->cea = (int16_t)hexval(a, 2); out(e, "OK\r"); prompt(e); return; }
        out(e, "?\r"); prompt(e); return;
    }
    if (!strncmp(c, "TA", 2) && allhex(c + 2, 2)) { e->ta = (uint8_t)hexval(c + 2, 2); out(e, "OK\r"); prompt(e); return; }
    if (!strncmp(c, "CP", 2) && allhex(c + 2, 2)) { e->cp = (uint8_t)(hexval(c + 2, 2) & 0x1F); out(e, "OK\r"); prompt(e); return; }
    if (!strncmp(c, "ST", 2) && allhex(c + 2, 2)) {
        unsigned v = hexval(c + 2, 2);
        e->timeout_ms = (uint16_t)(v ? v * 4 : 200);
        out(e, "OK\r"); prompt(e); return;
    }
    // accepted and ignored: adaptive timing, memory, flow-control tweaks, CAN formatting options, K-line timing
    static const char *const ok[] = {"AT0", "AT1", "AT2", "M0", "M1", "AL", "NL", "CFC0", "CFC1", "FCSM0", "FCSM1", "KW0", "KW1",
                                     "AR", "BI", "CSM0", "CSM1", "V0", "V1", "D0", "D1", "R0", "R1", "IB10", "IB96", NULL};
    for (int i = 0; ok[i]; i++) if (!strcmp(c, ok[i])) { out(e, "OK\r"); prompt(e); return; }
    if (!strncmp(c, "FCSH", 4) || !strncmp(c, "FCSD", 4) || !strncmp(c, "CF", 2) || !strncmp(c, "CM", 2) || !strncmp(c, "SW", 2) ||
        !strncmp(c, "WM", 2) || !strncmp(c, "IIA", 3) || !strncmp(c, "SR", 2)) { out(e, "OK\r"); prompt(e); return; }
    out(e, "?\r"); prompt(e);
}

static void command(vl_elm *e, uint64_t now) {
    char c[96];
    size_t o = 0;
    for (size_t i = 0; i < e->ln && o + 1 < sizeof c; i++) if (e->line[i] != ' ' && e->line[i] != '\t') c[o++] = (char)toupper((unsigned char)e->line[i]);
    c[o] = 0;
    if (e->echo) { out(e, e->line); out(e, "\r"); }
    if (!o) { prompt(e); return; }
    if (!strncmp(c, "AT", 2)) { at(e, c + 2); return; }
    if (!strncmp(c, "ST", 2) && !allhex(c, o)) { out(e, "?\r"); prompt(e); return; }  // STN extensions not provided
    request(e, c, now);
}

void vl_elm_input(vl_elm *e, const char *b, size_t n, uint64_t now) {
    for (size_t i = 0; i < n; i++) {
        char ch = b[i];
        if (e->monitor) { e->monitor = false; out(e, "\rSTOPPED\r"); prompt(e); continue; }
        if (e->busy) continue;                          // ELM ignores input while it works
        if (ch == '\n') continue;
        if (ch == '\r') { e->line[e->ln] = 0; command(e, now); e->ln = 0; continue; }
        if (e->ln + 1 < sizeof e->line) e->line[e->ln++] = ch;
    }
}

void vl_elm_rx(vl_elm *e, uint8_t ch, const vl_frame *f, uint64_t now) {
    if (ch != e->ch) return;
    if (e->monitor) { print_frame(e, f); return; }
    if (!e->busy || !is_can(e)) return;
    if (e->txp.st == VL_TP_WAIT_FC) { vl_tp_rx(&e->txp, f, now); return; }
    uint32_t fc;
    if (!rx_match(e, f, &fc)) return;
    e->last_rx = now;
    if (e->headers) print_frame(e, f);
    int slot = -1;
    for (int i = 0; i < VL_ELM_RESP; i++) if (e->rsp[i].used && e->rsp[i].rx_id == f->id) slot = i;
    if (slot < 0) {
        for (int i = 0; i < VL_ELM_RESP && slot < 0; i++) if (!e->rsp[i].used) slot = i;
        if (slot < 0) return;
        vl_tp_cfg c = vl_tp_cfg_normal(fc, f->id, f->ext);
        c.rx_ea = e->cea >= 0 ? e->ta : -1;
        c.tx_ea = e->cea;
        vl_tp_init(&e->rsp[slot].tp, &c, e->rsp[slot].buf, sizeof e->rsp[slot].buf);
        e->rsp[slot].tp.st = VL_TP_TX_DONE;
        e->rsp[slot].used = true; e->rsp[slot].rx_id = f->id;
    }
    vl_elm_rsp *r = &e->rsp[slot];
    vl_tp_rx(&r->tp, f, now);
    vl_frame fcf;
    while (vl_tp_poll(&r->tp, now, &fcf)) (void)e->io.can_tx(e->io.u, e->ch, &fcf);  // flow control to that ECU
    if (vl_tp_done(&r->tp)) {
        if (vl_uds_pending(r->buf, r->tp.len)) { vl_tp_reset(&r->tp); r->tp.st = VL_TP_TX_DONE; e->deadline = now + 5000; return; }
        if (!e->headers) print_msg(e, r->buf, r->tp.len);
        e->got++;
        vl_tp_reset(&r->tp); r->tp.st = VL_TP_TX_DONE;
        if (e->want && e->got >= e->want) finish(e);
    }
}

void vl_elm_k_init_done(vl_elm *e, bool ok, uint64_t now) {
    if (!e->k_init_pending) return;
    e->k_init_pending = false;
    if (!ok) { out(e, "ERROR\r"); e->busy = false; prompt(e); return; }
    out(e, "OK\r");
    e->k_ready = true;
    k_send_msg(e, e->kq, e->kqlen, now);
}

void vl_elm_k_rx(vl_elm *e, const uint8_t *b, size_t n, uint64_t now) {
    for (size_t i = 0; i < n; i++) {
        if (e->kecho) { e->kecho--; continue; }
        if (e->krxn < sizeof e->krx) e->krx[e->krxn++] = b[i];
    }
    if (n) e->k_last = now;
}

static void k_flush(vl_elm *e) {
    // split the byte stream into messages: 3 header bytes, data, checksum (length from the format byte when present)
    size_t i = 0;
    while (i + 4 <= e->krxn) {
        size_t len;
        if (e->proto != 3 && (e->krx[i] & 0x3F)) len = 3 + (e->krx[i] & 0x3F) + 1;
        else {   // ISO 9141: no length; take everything up to the end of this burst
            len = e->krxn - i;
        }
        if (i + len > e->krxn) break;
        uint8_t cs = 0;
        for (size_t k = 0; k + 1 < len; k++) cs = (uint8_t)(cs + e->krx[i + k]);
        if (cs != e->krx[i + len - 1]) { out(e, "<DATA ERROR\r"); break; }
        if (e->headers) { for (size_t k = 0; k < len; k++) hexbyte(e, e->krx[i + k], k == 0); out(e, "\r"); }
        else { print_msg(e, e->krx + i + 3, len - 4); }
        e->got++;
        i += len;
    }
    e->krxn = 0;
}

void vl_elm_step(vl_elm *e, uint64_t now) {
    if (!e->busy) return;
    if (e->k_init_pending) {
        if (now >= e->deadline) { e->k_init_pending = false; out(e, "ERROR\r"); e->busy = false; prompt(e); }
        return;
    }
    if (!is_can(e)) {
        if (e->krxn && now - e->k_last > 30) k_flush(e);           // P2/P3: message gap
        if (now >= e->deadline || (e->want && e->got >= e->want)) finish(e);
        return;
    }
    if (e->txp.st == VL_TP_WAIT_FC || e->txp.st == VL_TP_TX_CF) {
        vl_frame f;
        while (vl_tp_poll(&e->txp, now, &f)) (void)e->io.can_tx(e->io.u, e->ch, &f);
    }
    for (int i = 0; i < VL_ELM_RESP; i++) if (e->rsp[i].used && e->rsp[i].tp.st == VL_TP_RX_CF) {
        vl_frame f;
        while (vl_tp_poll(&e->rsp[i].tp, now, &f)) (void)e->io.can_tx(e->io.u, e->ch, &f);
        e->deadline = now + e->timeout_ms;   // a transfer is in progress
    }
    if (now >= e->deadline && now - e->last_rx >= e->timeout_ms) finish(e);
}
