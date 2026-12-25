// See vl_isotp.h. ISO 15765-2:2016 single/first/consecutive/flow-control frames, classic and FD (escape SF).
#include "vl_isotp.h"
#include <string.h>

vl_tp_cfg vl_tp_cfg_normal(uint32_t tx, uint32_t rx, bool ext29) {
    vl_tp_cfg c = {.tx_id = tx, .rx_id = rx, .ext29 = ext29, .tx_ea = -1, .rx_ea = -1, .fd = false, .fd_len = 8,
                   .pad = 0xCC, .bs = 0, .stmin_ms = 0, .n_bs_ms = 1000, .n_cr_ms = 1000, .max_wait = 10};
    return c;
}
vl_tp_cfg vl_tp_cfg_bmw(uint8_t ecu) {
    vl_tp_cfg c = vl_tp_cfg_normal(0x6F1, 0x600u + ecu, false);
    c.tx_ea = ecu; c.rx_ea = 0xF1; c.pad = 0xFF;
    return c;
}

void vl_tp_init(vl_tp *t, const vl_tp_cfg *c, uint8_t *buf, size_t cap) {
    memset(t, 0, sizeof *t);
    t->c = *c;
    if (!t->c.fd || t->c.fd_len < 8 || !vl_fd_len_valid(t->c.fd_len)) t->c.fd_len = 8;
    t->buf = buf;
    t->cap = cap > VL_TP_MAX ? VL_TP_MAX : cap;
}
void vl_tp_reset(vl_tp *t) {
    t->st = VL_TP_IDLE; t->err = VL_TPE_NONE; t->len = t->off = 0; t->sn = 0; t->bs_left = 0; t->waits = 0; t->fc_pending = false;
}

static unsigned ea_n(int16_t ea) { return ea >= 0 ? 1u : 0u; }
static uint8_t frame_len(const vl_tp *t) { return t->c.fd ? t->c.fd_len : 8; }
// Largest SF payload for the configured frame type.
static size_t sf_max(const vl_tp *t) {
    unsigned o = ea_n(t->c.tx_ea);
    return t->c.fd && t->c.fd_len > 8 ? (size_t)t->c.fd_len - 2u - o : 7u - o;
}

static void start_frame(const vl_tp *t, vl_frame *f) {
    memset(f, 0, sizeof *f);
    f->id = t->c.tx_id; f->ext = t->c.ext29; f->fd = t->c.fd; f->brs = t->c.fd;
    if (t->c.tx_ea >= 0) f->data[0] = (uint8_t)t->c.tx_ea;
}
static void pad_to(const vl_tp *t, vl_frame *f, uint8_t used) {
    uint8_t L = t->c.fd ? vl_fd_len(used < 8 ? 8 : used) : 8;
    for (uint8_t i = used; i < L; i++) f->data[i] = t->c.pad;
    f->len = L;
}

bool vl_tp_send(vl_tp *t, const uint8_t *msg, size_t len, uint64_t now) {
    if (t->st != VL_TP_IDLE && t->st != VL_TP_RX_DONE && t->st != VL_TP_TX_DONE && t->st != VL_TP_ERR) { t->err = VL_TPE_BUSY; return false; }
    if (len == 0 || len > t->cap) { t->err = VL_TPE_TOO_LONG; return false; }
    memmove(t->buf, msg, len);
    t->len = len; t->off = 0; t->sn = 1; t->waits = 0; t->err = VL_TPE_NONE; t->fc_pending = false;
    t->st = len <= sf_max(t) ? VL_TP_TX_SF : VL_TP_TX_FF;
    t->t = now;
    return true;
}

bool vl_tp_poll(vl_tp *t, uint64_t now, vl_frame *f) {
    unsigned o = ea_n(t->c.tx_ea);
    switch (t->st) {
    case VL_TP_TX_SF: {
        start_frame(t, f);
        uint8_t used;
        if (t->len <= 7u - o) { f->data[o] = (uint8_t)t->len; memcpy(&f->data[o + 1], t->buf, t->len); used = (uint8_t)(o + 1 + t->len); }
        else { f->data[o] = 0; f->data[o + 1] = (uint8_t)t->len; memcpy(&f->data[o + 2], t->buf, t->len); used = (uint8_t)(o + 2 + t->len); }
        pad_to(t, f, used);
        t->off = t->len; t->st = VL_TP_TX_DONE; t->t = now;
        return true;
    }
    case VL_TP_TX_FF: {
        start_frame(t, f);
        f->data[o] = (uint8_t)(0x10 | ((t->len >> 8) & 0x0F));
        f->data[o + 1] = (uint8_t)(t->len & 0xFF);
        size_t n = (size_t)frame_len(t) - 2u - o;
        memcpy(&f->data[o + 2], t->buf, n);
        f->len = frame_len(t);
        t->off = n; t->sn = 1; t->st = VL_TP_WAIT_FC; t->t = now;
        return true;
    }
    case VL_TP_WAIT_FC:
        if (now - t->t > t->c.n_bs_ms) { t->st = VL_TP_ERR; t->err = VL_TPE_TIMEOUT_BS; }
        return false;
    case VL_TP_TX_CF: {
        if (now < t->next_cf) return false;
        start_frame(t, f);
        f->data[o] = (uint8_t)(0x20 | (t->sn & 0x0F));
        size_t room = (size_t)frame_len(t) - 1u - o, left = t->len - t->off, n = left < room ? left : room;
        memcpy(&f->data[o + 1], t->buf + t->off, n);
        pad_to(t, f, (uint8_t)(o + 1 + n));
        t->off += n; t->sn = (uint8_t)((t->sn + 1) & 0x0F);
        if (t->off >= t->len) { t->st = VL_TP_TX_DONE; t->t = now; return true; }
        if (t->peer_bs && --t->bs_left == 0) { t->st = VL_TP_WAIT_FC; t->t = now; }
        t->next_cf = now + t->peer_stmin;
        return true;
    }
    case VL_TP_RX_CF:
        if (t->fc_pending) {
            start_frame(t, f);
            f->data[o] = 0x30; f->data[o + 1] = t->c.bs; f->data[o + 2] = t->c.stmin_ms;
            pad_to(t, f, (uint8_t)(o + 3));
            if (f->fd) f->len = 8;
            t->fc_pending = false; t->bs_left = t->c.bs; t->t = now;
            return true;
        }
        if (now - t->t > t->c.n_cr_ms) { t->st = VL_TP_ERR; t->err = VL_TPE_TIMEOUT_CR; }
        return false;
    default:
        return false;
    }
}

static uint8_t stmin_ms(uint8_t v) {
    if (v <= 0x7F) return v;
    if (v >= 0xF1 && v <= 0xF9) return 1;   // 100..900 us rounded up to the 1 ms clock (slower is always allowed)
    return 0x7F;                            // reserved values: use the maximum
}

bool vl_tp_rx(vl_tp *t, const vl_frame *f, uint64_t now) {
    if (f->id != t->c.rx_id || f->ext != t->c.ext29) return false;
    unsigned o = ea_n(t->c.rx_ea);
    if (o && (f->len < 1 || f->data[0] != (uint8_t)t->c.rx_ea)) return false;
    if (f->len < o + 1) return true;
    uint8_t pci = f->data[o] >> 4;
    bool can_start = t->st == VL_TP_IDLE || t->st == VL_TP_TX_DONE || t->st == VL_TP_ERR;
    switch (pci) {
    case 0: {
        if (!can_start) return true;
        size_t n = f->data[o] & 0x0F, at = o + 1;
        if (n == 0 && f->len > 8) { n = f->data[o + 1]; at = o + 2; }
        if (n == 0 || at + n > f->len) { t->st = VL_TP_ERR; t->err = VL_TPE_BAD_FRAME; return true; }
        if (n > t->cap) { t->st = VL_TP_ERR; t->err = VL_TPE_RX_TOO_LONG; return true; }
        memcpy(t->buf, &f->data[at], n);
        t->len = n; t->off = n; t->st = VL_TP_RX_DONE; t->err = VL_TPE_NONE;
        return true;
    }
    case 1: {
        if (!can_start || f->len < o + 2) return true;
        size_t n = ((size_t)(f->data[o] & 0x0F) << 8) | f->data[o + 1];
        if (n == 0 || n > t->cap) { t->st = VL_TP_ERR; t->err = VL_TPE_RX_TOO_LONG; return true; }
        size_t got = f->len - o - 2u;
        if (got > n) got = n;
        memcpy(t->buf, &f->data[o + 2], got);
        t->len = n; t->off = got; t->sn = 1; t->st = VL_TP_RX_CF; t->err = VL_TPE_NONE; t->fc_pending = true; t->t = now;
        return true;
    }
    case 2: {
        if (t->st != VL_TP_RX_CF) return true;
        if ((f->data[o] & 0x0F) != t->sn) { t->st = VL_TP_ERR; t->err = VL_TPE_BAD_SN; return true; }
        size_t room = f->len - o - 1u, left = t->len - t->off, n = left < room ? left : room;
        memcpy(t->buf + t->off, &f->data[o + 1], n);
        t->off += n; t->sn = (uint8_t)((t->sn + 1) & 0x0F); t->t = now;
        if (t->off >= t->len) { t->st = VL_TP_RX_DONE; return true; }
        if (t->c.bs && --t->bs_left == 0) t->fc_pending = true;
        return true;
    }
    case 3: {
        if (t->st != VL_TP_WAIT_FC || f->len < o + 3) return true;
        uint8_t fs = f->data[o] & 0x0F;
        if (fs == 0) {
            t->peer_bs = f->data[o + 1]; t->bs_left = t->peer_bs; t->peer_stmin = stmin_ms(f->data[o + 2]);
            t->st = VL_TP_TX_CF; t->next_cf = now; t->waits = 0;
        } else if (fs == 1) {
            t->t = now;
            if (++t->waits > t->c.max_wait) { t->st = VL_TP_ERR; t->err = VL_TPE_WFT_OVRN; }
        } else { t->st = VL_TP_ERR; t->err = VL_TPE_OVERFLOW; }
        return true;
    }
    default:
        return true;
    }
}

const char *vl_tp_err_name(vl_tp_err e) {
    static const char *const n[] = {"none", "too_long", "timeout_bs", "timeout_cr", "bad_sn", "overflow", "wait_overrun",
                                    "bad_frame", "rx_too_long", "busy"};
    return (unsigned)e < sizeof n / sizeof n[0] ? n[e] : "invalid";
}
