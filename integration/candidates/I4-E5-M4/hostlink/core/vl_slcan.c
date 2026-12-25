// See vl_slcan.h.
#include "vl_slcan.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

static const uint32_t RATES[] = {10000, 20000, 50000, 100000, 125000, 250000, 500000, 800000, 1000000};
static const uint8_t FDL[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 20, 24, 32, 48, 64};

void vl_slcan_init(vl_slcan *s, const vl_vio *io, uint8_t ch, uint32_t bps, bool raw_tx) {
    memset(s, 0, sizeof *s);
    s->io = *io; s->ch = ch; s->session_bps = bps; s->raw_tx = raw_tx; s->bps = bps;
}

static void put(vl_slcan *s, const char *t) {
    size_t n = strlen(t);
    if (s->olen + n > sizeof s->out) { s->overrun++; return; }
    memcpy(s->out + s->olen, t, n);
    s->olen += n;
}
size_t vl_slcan_take(vl_slcan *s, char *dst, size_t cap) {
    size_t n = s->olen < cap ? s->olen : cap;
    memcpy(dst, s->out, n);
    memmove(s->out, s->out + n, s->olen - n);
    s->olen -= n;
    return n;
}

static int hx(char c) { return isdigit((unsigned char)c) ? c - '0' : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : -1; }
static bool num(const char *p, int n, uint32_t *v) {
    *v = 0;
    for (int i = 0; i < n; i++) { int d = hx(p[i]); if (d < 0) return false; *v = *v * 16 + (uint32_t)d; }
    return true;
}

static void frame_cmd(vl_slcan *s, const char *l, size_t n) {
    char c = l[0];
    bool ext = c == 'T' || c == 'R' || c == 'D' || c == 'B', rtr = c == 'r' || c == 'R', fd = c == 'd' || c == 'D' || c == 'b' || c == 'B';
    int idn = ext ? 8 : 3;
    uint32_t id, dl;
    if (n < (size_t)idn + 2 || !num(l + 1, idn, &id) || !num(l + 1 + idn, 1, &dl)) { put(s, "\a"); return; }
    uint8_t len = fd ? FDL[dl] : (uint8_t)(dl > 8 ? 8 : dl);
    if (rtr || (!fd && dl > 8) || (ext ? id > 0x1FFFFFFF : id > 0x7FF) || n != (size_t)idn + 2 + (rtr ? 0 : 2u * len)) { put(s, "\a"); return; }
    if (!s->open || s->listen_only || !s->raw_tx) { s->refused++; put(s, "\a"); return; }
    vl_frame f;
    memset(&f, 0, sizeof f);
    f.id = id; f.ext = ext; f.fd = fd; f.brs = c == 'b' || c == 'B'; f.len = len;
    for (unsigned i = 0; i < len; i++) { uint32_t b; num(l + idn + 2 + 2 * i, 2, &b); f.data[i] = (uint8_t)b; }
    if (!s->io.can_tx(s->io.u, s->ch, &f)) { s->refused++; put(s, "\a"); return; }
    s->tx++;
    put(s, ext ? "Z\r" : "z\r");
}

static void cmd(vl_slcan *s) {
    const char *l = s->line;
    size_t n = s->ln;
    if (!n) { put(s, "\r"); return; }
    char b[24];
    switch (l[0]) {
    case 'S':
        if (n == 2 && l[1] >= '0' && l[1] <= '8' && !s->open) {
            uint32_t want = RATES[l[1] - '0'];
            if (want != s->session_bps) { put(s, "\a"); return; }   // bitrate is fixed by the session started in the UI/API
            s->bps = want; put(s, "\r"); return;
        }
        put(s, "\a"); return;
    case 'Y': put(s, (n == 2 && !s->open) ? "\r" : "\a"); return;            // FD data rate follows the session
    case 'O': if (s->open) { put(s, "\a"); return; } s->open = true; s->listen_only = !s->raw_tx; put(s, "\r"); return;
    case 'L': if (s->open) { put(s, "\a"); return; } s->open = true; s->listen_only = true; put(s, "\r"); return;
    case 'C': s->open = false; put(s, "\r"); return;
    case 'V': put(s, "V1013\r"); return;
    case 'v': put(s, "vVCI-0.4\r"); return;
    case 'N': put(s, "NV001\r"); return;
    case 'F': snprintf(b, sizeof b, "F%02X\r", s->overrun ? 0x08 : 0); put(s, b); return;
    case 'Z': if (n == 2 && (l[1] == '0' || l[1] == '1')) { s->ts = l[1] == '1'; put(s, "\r"); return; } put(s, "\a"); return;
    case 'M': case 'm': case 'X': case 'W': case 'Q': put(s, "\r"); return;  // filters/options: accepted, not applied
    case 't': case 'T': case 'r': case 'R': case 'd': case 'D': case 'b': case 'B': frame_cmd(s, l, n); return;
    default: put(s, "\a"); return;
    }
}

void vl_slcan_input(vl_slcan *s, const char *b, size_t n, uint64_t now) {
    (void)now;
    for (size_t i = 0; i < n; i++) {
        if (b[i] == '\n') continue;
        if (b[i] == '\r') { s->line[s->ln] = 0; cmd(s); s->ln = 0; continue; }
        if (s->ln + 1 < sizeof s->line) s->line[s->ln++] = b[i];
    }
}

void vl_slcan_rx(vl_slcan *s, uint8_t ch, const vl_frame *f, uint64_t now) {
    if (ch != s->ch || !s->open) return;
    char t[180];
    size_t o = 0;
    char c = f->fd ? (f->brs ? 'b' : 'd') : 't';
    if (f->ext) c = (char)toupper((unsigned char)c);
    unsigned dl = 0;
    for (unsigned i = 0; i < 16; i++) if (FDL[i] == f->len) dl = i;
    o += (size_t)snprintf(t + o, sizeof t - o, f->ext ? "%c%08X%X" : "%c%03X%X", c, (unsigned)f->id, dl);
    for (unsigned i = 0; i < f->len; i++) o += (size_t)snprintf(t + o, sizeof t - o, "%02X", f->data[i]);
    if (s->ts) o += (size_t)snprintf(t + o, sizeof t - o, "%04X", (unsigned)(now % 60000));
    snprintf(t + o, sizeof t - o, "\r");
    s->rx++;
    put(s, t);
}
