#include "vl_core.h"
#include "sha256.h"
#include "simdiag_data.h"
#include "vl_vehicle.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define PAIR_SCHEME "VCI-PAIR-1"
#define N_ELEM(a) (sizeof(a) / sizeof((a)[0]))

const char *vl_link_name(vl_link l) { return l == VL_LINK_USB ? "usb" : l == VL_LINK_WIFI ? "wifi" : "unknown"; }

static void hex(const uint8_t *in, size_t n, char *out) {
    static const char d[] = "0123456789abcdef";
    for (size_t i = 0; i < n; i++) { out[2 * i] = d[in[i] >> 4]; out[2 * i + 1] = d[in[i] & 15]; }
    out[2 * n] = 0;
}

static int nib(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// Exactly 2n hex digits -> n bytes.
static bool unhex(const char *s, size_t slen, uint8_t *out, size_t n) {
    if (slen != 2 * n) return false;
    for (size_t i = 0; i < n; i++) {
        int a = nib(s[2 * i]), b = nib(s[2 * i + 1]);
        if (a < 0 || b < 0) return false;
        out[i] = (uint8_t)(a << 4 | b);
    }
    return true;
}

static bool ct_equal(const uint8_t *a, const uint8_t *b, size_t n) {
    uint8_t d = 0;
    for (size_t i = 0; i < n; i++) d |= a[i] ^ b[i];
    return d == 0;
}

__attribute__((format(printf, 3, 4))) static void reply(vl_resp *rs, int status, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(rs->body, sizeof rs->body, fmt, ap);
    va_end(ap);
    rs->status = status;
    rs->type = "application/json";
    rs->len = (n < 0) ? 0 : ((size_t)n >= sizeof rs->body ? sizeof rs->body - 1 : (size_t)n);
}

static void error(vl_resp *rs, int status, const char *code) { reply(rs, status, "{\"error\":\"%s\"}", code); }

// Find "key":"value" in a small flat JSON object. Value limited to printable ASCII without quotes/backslashes.
static bool field(const char *body, size_t len, const char *key, char *out, size_t cap) {
    if (!body || !cap) return false;
    size_t kl = strlen(key);
    for (size_t i = 0; i + kl + 2 <= len; i++) {
        if (body[i] != '"' || memcmp(body + i + 1, key, kl) != 0 || body[i + 1 + kl] != '"') continue;
        size_t j = i + kl + 2;
        while (j < len && (body[j] == ' ' || body[j] == '\t' || body[j] == '\r' || body[j] == '\n')) j++;
        if (j >= len || body[j] != ':') continue;
        j++;
        while (j < len && (body[j] == ' ' || body[j] == '\t' || body[j] == '\r' || body[j] == '\n')) j++;
        if (j >= len || body[j] != '"') return false;
        j++;
        size_t o = 0;
        while (j < len && body[j] != '"') {
            unsigned char ch = (unsigned char)body[j];
            if (ch < 0x20 || ch > 0x7e || ch == '\\' || o + 1 >= cap) return false;
            out[o++] = (char)ch;
            j++;
        }
        if (j >= len) return false;
        out[o] = 0;
        return true;
    }
    return false;
}

void vl_pair_key(const vl_store *s, uint8_t k[32]) { vl_hmac_sha256(s->pin, strlen(s->pin), s->salt, sizeof s->salt, k); }

static bool store_valid(const vl_store *s) {
    if (!s || s->magic != VL_MAGIC || s->version != VL_STORE_VERSION) return false;
    if (strnlen(s->pin, sizeof s->pin) != VL_PIN_LEN) return false;
    for (int i = 0; i < VL_PIN_LEN; i++) if (s->pin[i] < '0' || s->pin[i] > '9') return false;
    for (int i = 0; i < VL_SLOTS; i++) if (s->slot[i].used > 1 || strnlen(s->slot[i].label, sizeof s->slot[i].label) == sizeof s->slot[i].label) return false;
    return true;
}

static uint64_t lock_for(uint32_t fails) {
    if (fails < VL_FREE_FAILS) return 0;
    uint32_t extra = fails - VL_FREE_FAILS;
    uint64_t ms = VL_LOCK_BASE_MS;
    while (extra-- && ms < VL_LOCK_MAX_MS) ms *= 2;
    return ms > VL_LOCK_MAX_MS ? VL_LOCK_MAX_MS : ms;
}

bool vl_init(vl_ctx *c, const vl_platform *p, const vl_store *loaded) {
    memset(c, 0, sizeof *c);
    c->p = *p;
    if (store_valid(loaded)) {
        c->st = *loaded;
        // A lockout survives reboot: power-cycling must not reset the guessing budget.
        c->lock_until = c->p.now_ms(c->p.ctx) + lock_for(c->st.fails);
        return false;
    }
    memset(&c->st, 0, sizeof c->st);
    c->st.magic = VL_MAGIC;
    c->st.version = VL_STORE_VERSION;
    for (int i = 0; i < VL_PIN_LEN;) {
        uint8_t b;
        c->p.random(c->p.ctx, &b, 1);
        if (b < 250) c->st.pin[i++] = (char)('0' + b % 10); // rejection sampling, no modulo bias
    }
    c->p.random(c->p.ctx, c->st.salt, sizeof c->st.salt);
    c->p.save(c->p.ctx, &c->st);
    return true;
}

void vl_revoke_all(vl_ctx *c) {
    memset(c->st.slot, 0, sizeof c->st.slot);
    c->p.save(c->p.ctx, &c->st);
}

static int auth_slot(vl_ctx *c, const char *auth) {
    uint8_t tok[16], h[32];
    if (!auth || strncmp(auth, "Bearer ", 7) != 0 || !unhex(auth + 7, strlen(auth + 7), tok, sizeof tok)) return -1;
    vl_sha256(tok, sizeof tok, h);
    int found = -1;
    for (int i = 0; i < VL_SLOTS; i++) // scan every slot, constant work
        if (c->st.slot[i].used && ct_equal(c->st.slot[i].hash, h, 32)) found = i;
    return found;
}

static bool host_ok(const vl_ctx *c, const char *host) {
    if (!c->p.hosts) return true;
    if (!host) return false;
    for (const char *const *h = c->p.hosts; *h; h++) {
        size_t n = strlen(*h);
        if (strlen(host) != n) continue;
        bool same = true;
        for (size_t i = 0; i < n && same; i++) {
            char a = host[i], b = (*h)[i];
            if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
            if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
            same = a == b;
        }
        if (same) return true;
    }
    return false;
}

bool vl_host_allowed(const vl_ctx *c, const char *host) { return host_ok(c, host); }

static void proof_msg(const char *tag, const char *dev, const char *nonce, const char *cnonce, char *out, size_t cap) {
    snprintf(out, cap, "%s|%s|%s|%s", tag, dev, nonce, cnonce);
}

static void pair_begin(vl_ctx *c, uint64_t now, vl_resp *rs) {
    if (now < c->lock_until) { reply(rs, 429, "{\"error\":\"locked\",\"retry_ms\":%llu}", (unsigned long long)(c->lock_until - now)); return; }
    int pick = 0;
    for (int i = 0; i < VL_PENDING; i++) {
        if (c->pend[i].used || c->pend[i].expires <= now) { pick = i; break; }
        if (c->pend[i].expires < c->pend[pick].expires) pick = i;
    }
    vl_pending *pd = &c->pend[pick];
    c->p.random(c->p.ctx, pd->nonce, sizeof pd->nonce);
    pd->expires = now + VL_CHALLENGE_MS;
    pd->used = false;
    char n[33], s[33];
    hex(pd->nonce, 16, n);
    hex(c->st.salt, 16, s);
    reply(rs, 200, "{\"scheme\":\"" PAIR_SCHEME "\",\"device\":\"%s\",\"nonce\":\"%s\",\"salt\":\"%s\",\"expires_ms\":%u}",
          c->p.device_id, n, s, (unsigned)VL_CHALLENGE_MS);
}

static void pair_finish(vl_ctx *c, const vl_req *rq, uint64_t now, vl_resp *rs) {
    char nonce[40], cnonce[40], proof[72], label[64];
    uint8_t nb[16], cb[16], pb[32];
    if (now < c->lock_until) { reply(rs, 429, "{\"error\":\"locked\",\"retry_ms\":%llu}", (unsigned long long)(c->lock_until - now)); return; }
    if (!field(rq->body, rq->body_len, "nonce", nonce, sizeof nonce) || !unhex(nonce, strlen(nonce), nb, 16) ||
        !field(rq->body, rq->body_len, "cnonce", cnonce, sizeof cnonce) || !unhex(cnonce, strlen(cnonce), cb, 16) ||
        !field(rq->body, rq->body_len, "proof", proof, sizeof proof) || !unhex(proof, strlen(proof), pb, 32)) {
        error(rs, 400, "bad_request");
        return;
    }
    if (!field(rq->body, rq->body_len, "label", label, sizeof label)) strcpy(label, "client");
    int pi = -1;
    for (int i = 0; i < VL_PENDING; i++)
        if (!c->pend[i].used && c->pend[i].expires > now && ct_equal(c->pend[i].nonce, nb, 16)) pi = i;
    if (pi < 0) { error(rs, 410, "challenge_unknown_or_expired"); return; }
    c->pend[pi].used = true; // single use, success or not
    for (size_t i = 0; i < 32; i++) { char ch = nonce[i]; if (ch >= 'A' && ch <= 'F') nonce[i] = (char)(ch - 'A' + 'a'); }
    for (size_t i = 0; i < 32; i++) { char ch = cnonce[i]; if (ch >= 'A' && ch <= 'F') cnonce[i] = (char)(ch - 'A' + 'a'); }
    uint8_t k[32], want[32];
    char msg[160];
    vl_pair_key(&c->st, k);
    proof_msg(PAIR_SCHEME, c->p.device_id, nonce, cnonce, msg, sizeof msg);
    vl_hmac_sha256(k, 32, msg, strlen(msg), want);
    if (!ct_equal(want, pb, 32)) {
        c->st.fails++;
        c->lock_until = now + lock_for(c->st.fails);
        c->p.save(c->p.ctx, &c->st);
        reply(rs, 403, "{\"error\":\"bad_proof\",\"fails\":%u,\"retry_ms\":%llu}", (unsigned)c->st.fails,
              (unsigned long long)(c->lock_until - now));
        return;
    }
    // Choose a free slot, else replace the oldest pairing.
    int si = -1;
    for (int i = 0; i < VL_SLOTS && si < 0; i++) if (!c->st.slot[i].used) si = i;
    if (si < 0) {
        si = 0;
        for (int i = 1; i < VL_SLOTS; i++) if (c->st.slot[i].serial < c->st.slot[si].serial) si = i;
    }
    uint8_t tok[16];
    c->p.random(c->p.ctx, tok, sizeof tok);
    vl_slot *s = &c->st.slot[si];
    memset(s, 0, sizeof *s);
    s->used = 1;
    s->link = (uint8_t)rq->link;
    vl_sha256(tok, sizeof tok, s->hash);
    size_t o = 0;
    for (size_t i = 0; label[i] && o < sizeof s->label - 1; i++) {
        char ch = label[i];
        bool ok = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == ' ' || ch == '.' || ch == '-' || ch == '_';
        s->label[o++] = ok ? ch : '_';
    }
    s->serial = ++c->st.serial;
    c->st.fails = 0;
    c->lock_until = 0;
    if (!c->p.save(c->p.ctx, &c->st)) { memset(s, 0, sizeof *s); error(rs, 500, "store_failed"); return; }
    char th[33], sp[65];
    uint8_t sproof[32];
    hex(tok, 16, th);
    proof_msg(PAIR_SCHEME "-S", c->p.device_id, nonce, cnonce, msg, sizeof msg);
    vl_hmac_sha256(k, 32, msg, strlen(msg), sproof);
    hex(sproof, 32, sp);
    reply(rs, 200, "{\"token\":\"%s\",\"server_proof\":\"%s\",\"slot\":%d}", th, sp, si);
}

static unsigned paired(const vl_ctx *c) {
    unsigned n = 0;
    for (int i = 0; i < VL_SLOTS; i++) n += c->st.slot[i].used;
    return n;
}

static void status(vl_ctx *c, const vl_req *rq, uint64_t now, vl_resp *rs) {
    const vl_veh *V = c->veh;
    vl_live L;
    memset(&L, 0, sizeof L);
    c->p.live(c->p.ctx, &L);
    reply(rs, 200,
          "{\"api\":%d,\"device\":\"%s\",\"fw\":\"%s\",\"build\":\"%s\",\"pcb\":\"%s\",\"uptime_ms\":%llu,\"boot_count\":%u,"
          "\"link\":\"%s\",\"links\":{\"usb\":{\"kind\":\"USB CDC-NCM on J1\",\"vbus\":%s,\"vbus_mv\":%u,\"mounted\":%s,\"net_up\":%s,\"requests\":%u},"
          "\"wifi\":{\"kind\":\"Wi-Fi SoftAP\",\"ap_up\":%s,\"ssid\":\"%s\",\"clients\":%u,\"requests\":%u}},"
          "\"power\":{\"source\":\"%s\",\"vbus_mv\":%u,\"prot_mv\":%u,\"policy\":\"%s\",\"softap_allowed\":%s,\"wifi_max_dbm\":%d},"
          "\"activation\":{\"available\":%s,\"state\":\"%s\",\"fault\":\"%s\",\"pin8_mv\":%d},"
          "\"vehicle\":{\"isolated\":%s,\"api\":%s,\"session\":\"%s\",\"bridge\":%s,\"can_tx\":\"%s\",\"k_line\":\"%s\",\"eth_phy\":\"%s\"},"
          "\"paired_clients\":%u,\"sim\":{\"dataset\":\"" SIMDIAG_NAME "\",\"sha\":\"" SIMDIAG_SHA "\"}}",
          VL_API_VERSION, c->p.device_id, c->p.fw_version, c->p.build_id, c->p.pcb_sha, (unsigned long long)now, L.boot_count,
          vl_link_name(rq->link), L.usb_vbus ? "true" : "false", L.usb_vbus_mv, L.usb_mounted ? "true" : "false",
          L.usb_net_up ? "true" : "false", (unsigned)c->requests[VL_LINK_USB], L.wifi_ap_up ? "true" : "false",
          L.wifi_ssid ? L.wifi_ssid : "", L.wifi_clients, (unsigned)c->requests[VL_LINK_WIFI],
          L.power_source ? L.power_source : "unknown", L.usb_vbus_mv, L.prot_mv, L.power_policy ? L.power_policy : "unknown",
          L.softap_allowed ? "true" : "false", L.wifi_max_dbm, V && vl_profile_get(V->pf)->act8 ? "true" : "false",
          L.act_state ? L.act_state : "off", L.act_fault ? L.act_fault : "none", L.pin8_mv,
          L.vehicle_isolated ? "true" : "false", V ? "true" : "false", V && V->sess.active ? vl_mode_name(V->sess.req.mode) : "none",
          V && V->hw.bridge ? "true" : "false", V && V->hw.tx_allowed ? "gated_by_policy" : "inhibited",
          V && !V->hw.k_block ? "enabled" : "blocked", V && V->hw.phy_reset_n ? "active" : "held_in_reset", paired(c));
}

static void sim(vl_resp *rs, uint64_t now) {
    unsigned seq = (unsigned)(now / 1000u);
    const simdiag_live *s = &SIMDIAG_LIVE[seq % SIMDIAG_N];
    char *b = rs->body;
    size_t cap = sizeof rs->body, n = 0;
#define PUT(...) do { int k = snprintf(b + n, cap - n, __VA_ARGS__); if (k < 0 || (size_t)k >= cap - n) { error(rs, 500, "overflow"); return; } n += (size_t)k; } while (0)
    PUT("{\"simulated\":true,\"dataset\":\"" SIMDIAG_NAME "\",\"sha\":\"" SIMDIAG_SHA "\",\"seq\":%u,\"index\":%u,\"ecus\":[", seq, seq % SIMDIAG_N);
    for (size_t i = 0; i < N_ELEM(SIMDIAG_ECUS); i++)
        PUT("%s{\"addr\":\"%s\",\"name\":\"%s\",\"sw\":\"%s\"}", i ? "," : "", SIMDIAG_ECUS[i].addr, SIMDIAG_ECUS[i].name, SIMDIAG_ECUS[i].sw);
    PUT("],\"dtcs\":[");
    for (size_t i = 0; i < N_ELEM(SIMDIAG_DTCS); i++)
        PUT("%s{\"ecu\":\"%s\",\"code\":\"%s\",\"status\":\"%s\",\"text\":\"%s\"}", i ? "," : "", SIMDIAG_DTCS[i].ecu,
            SIMDIAG_DTCS[i].code, SIMDIAG_DTCS[i].status, SIMDIAG_DTCS[i].text);
    PUT("],\"live\":{\"rpm\":%u,\"coolant_c\":%u,\"battery_cv\":%u}}", s->rpm, s->coolant_c, s->battery_cv);
#undef PUT
    rs->status = 200;
    rs->type = "application/json";
    rs->len = n;
}

int vl_handle(vl_ctx *c, const vl_req *rq, vl_resp *rs) {
    uint64_t now = c->p.now_ms(c->p.ctx);
    rs->len = 0;
    rs->body[0] = 0;
    if ((unsigned)rq->link >= VL_LINK_N) { error(rs, 500, "bad_link"); return rs->status; }
    if (!host_ok(c, rq->host)) { error(rs, 403, "bad_host"); return rs->status; }
    c->requests[rq->link]++;
    const char *p = rq->path ? rq->path : "";
    bool get = rq->method && !strcmp(rq->method, "GET"), post = rq->method && !strcmp(rq->method, "POST");
    // Fixed refusals first: they do not depend on pairing and cannot be unlocked from the host link.
    if (!strncmp(p, "/api/vehicle", 12) && !c->veh) { error(rs, 403, "vehicle_access_disabled_in_this_build"); return rs->status; }
    if (!strcmp(p, "/api/fw") || !strncmp(p, "/api/fw/", 8)) { error(rs, 403, "firmware_update_disabled_in_this_build"); return rs->status; }
    int slot = auth_slot(c, rq->auth);
    if (!strcmp(p, "/api/hello")) {
        if (!get) { error(rs, 405, "method"); return rs->status; }
        uint64_t lock = now < c->lock_until ? c->lock_until - now : 0;
        reply(rs, 200, "{\"api\":%d,\"product\":\"Autonomous-VCI\",\"device\":\"%s\",\"fw\":\"%s\",\"build\":\"%s\",\"pcb\":\"%s\","
              "\"link\":\"%s\",\"paired\":%s,\"lock_ms\":%llu,\"vehicle_api\":%s,\"acceptance\":\"%s\"}",
              VL_API_VERSION, c->p.device_id, c->p.fw_version, c->p.build_id, c->p.pcb_sha, vl_link_name(rq->link),
              slot >= 0 ? "true" : "false", (unsigned long long)lock, c->veh ? "true" : "false",
              c->veh ? vl_accept_name(((const vl_veh *)c->veh)->accept) : "none");
        return rs->status;
    }
    if (!strcmp(p, "/api/pair/begin")) { if (!post) error(rs, 405, "method"); else pair_begin(c, now, rs); return rs->status; }
    if (!strcmp(p, "/api/pair/finish")) { if (!post) error(rs, 405, "method"); else pair_finish(c, rq, now, rs); return rs->status; }
    bool veh = !strcmp(p, "/api/vehicle") || !strncmp(p, "/api/vehicle/", 13);
    bool known = veh || !strcmp(p, "/api/status") || !strcmp(p, "/api/sim") || !strcmp(p, "/api/logout");
    if (!known) { error(rs, 404, "not_found"); return rs->status; }
    if (slot < 0) { error(rs, 401, "pairing_required"); return rs->status; }
    if (veh) {
        size_t n = 0;
        rs->status = vl_veh_api(c->veh, get ? "GET" : post ? "POST" : "OTHER", p, rq->body, rq->body ? rq->body_len : 0, (int)rq->link,
                                rs->body, sizeof rs->body, &n);
        rs->type = "application/json";
        rs->len = n;
        return rs->status;
    }
    if (!strcmp(p, "/api/status")) { if (!get) error(rs, 405, "method"); else status(c, rq, now, rs); return rs->status; }
    if (!strcmp(p, "/api/sim")) { if (!get) error(rs, 405, "method"); else sim(rs, now); return rs->status; }
    if (!post) { error(rs, 405, "method"); return rs->status; }
    memset(&c->st.slot[slot], 0, sizeof c->st.slot[slot]);
    c->p.save(c->p.ctx, &c->st);
    reply(rs, 200, "{\"revoked\":%d}", slot);
    return rs->status;
}
