// See vl_bridge.h.
#include "vl_bridge.h"
#include <string.h>

void vl_br_init(vl_bridge *b) { memset(b, 0, sizeof *b); b->host = VL_BP_USB; }

void vl_br_set(vl_bridge *b, bool active, vl_bport host, uint64_t now) {
    (void)now;
    if (host != VL_BP_USB && host != VL_BP_WIFI) active = false;
    if (b->active != active || b->host != host) memset(b->tab, 0, sizeof b->tab);
    b->active = active;
    b->host = host;
}

static bool is_group(const uint8_t *m) { return m[0] & 1; }
static bool eq(const uint8_t *a, const uint8_t *b) { return memcmp(a, b, 6) == 0; }

static bool is_local(const vl_bridge *b, const uint8_t *m) {
    for (int p = VL_BP_USB; p <= VL_BP_WIFI; p++) if (eq(b->local_mac[p], m)) return true;
    return false;
}

static void learn(vl_bridge *b, const uint8_t *src, vl_bport p, uint64_t now) {
    int free_i = -1, old_i = 0;
    for (int i = 0; i < VL_BR_MACS; i++) {
        if (b->tab[i].used && eq(b->tab[i].mac, src)) { b->tab[i].port = (uint8_t)p; b->tab[i].seen = now; return; }
        if (!b->tab[i].used && free_i < 0) free_i = i;
        if (b->tab[i].seen < b->tab[old_i].seen) old_i = i;
    }
    int i = free_i >= 0 ? free_i : old_i;
    memcpy(b->tab[i].mac, src, 6); b->tab[i].port = (uint8_t)p; b->tab[i].used = true; b->tab[i].seen = now;
}
static int lookup(vl_bridge *b, const uint8_t *dst, uint64_t now) {
    for (int i = 0; i < VL_BR_MACS; i++)
        if (b->tab[i].used && eq(b->tab[i].mac, dst)) {
            if (now > b->tab[i].seen && now - b->tab[i].seen > VL_BR_AGE_MS) { b->tab[i].used = false; return -1; }
            return b->tab[i].port;
        }
    return -1;
}

uint32_t vl_br_decide(vl_bridge *b, vl_bport in, const uint8_t *f, size_t len, uint64_t now) {
    if ((unsigned)in >= VL_BP_LOCAL) return 0;
    if (len < VL_BR_MIN || len > VL_BR_MAX) { b->drop_len++; return 0; }
    const uint8_t *dst = f, *src = f + 6;
    uint16_t et = (uint16_t)(f[12] << 8 | f[13]);
    if (is_group(src)) { b->drop_src++; return 0; }
    if (is_local(b, src)) { b->drop_loop++; return 0; }  // our own frame came back: loop
    bool host_in = in == VL_BP_USB || in == VL_BP_WIFI;
    if (!b->active || (host_in && in != b->host)) {
        // 0.3.0 behaviour: host frames reach only the box; vehicle frames go nowhere.
        if (in == VL_BP_CAR) { b->drop_inactive++; return 0; }
        b->fwd[VL_BP_LOCAL]++;
        return VL_BM(VL_BP_LOCAL);
    }
    // Only IPv4, ARP and IPv6 cross the bridge (HSFZ and DoIP are IP based). Everything else stays local / dropped.
    bool ip = et == 0x0800 || et == 0x0806 || et == 0x86DD;
    learn(b, src, in, now);
    uint32_t other = in == VL_BP_CAR ? VL_BM(b->host) : VL_BM(VL_BP_CAR);
    uint32_t out;
    if (eq(dst, b->local_mac[b->host])) out = VL_BM(VL_BP_LOCAL);   // to the box itself (either side)
    else if (is_group(dst)) out = other | VL_BM(VL_BP_LOCAL);       // broadcast/multicast: other side + box
    else {
        int p = lookup(b, dst, now);
        if (p == (int)in) return 0;                                 // destination on the ingress segment: filter
        out = p >= 0 ? VL_BM(p) : other;                            // unknown unicast: other side only
    }
    if (!ip) {
        out &= VL_BM(VL_BP_LOCAL);                                  // non-IP never crosses; the box may still see it
        if (!out) { b->drop_type++; return 0; }
    }
    for (int p = 0; p < VL_BP_N; p++) if (out & VL_BM(p)) b->fwd[p]++;
    return out;
}

uint32_t vl_br_local_out(vl_bridge *b, vl_bport port, const uint8_t *f, size_t len, uint64_t now) {
    if (port != VL_BP_USB && port != VL_BP_WIFI) return 0;
    if (!b->active || port != b->host || len < VL_BR_MIN || len > VL_BR_MAX) return VL_BM(port);
    uint16_t et = (uint16_t)(f[12] << 8 | f[13]);
    bool ip = et == 0x0800 || et == 0x0806 || et == 0x86DD;
    if (!ip) return VL_BM(port);
    if (is_group(f)) return VL_BM(port) | VL_BM(VL_BP_CAR);
    int p = lookup(b, f, now);
    if (p == VL_BP_CAR) { b->fwd[VL_BP_CAR]++; return VL_BM(VL_BP_CAR); }
    if (p == (int)port) return VL_BM(port);
    return VL_BM(port) | VL_BM(VL_BP_CAR);
}
