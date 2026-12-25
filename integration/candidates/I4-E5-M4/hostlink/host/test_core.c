// Unit tests for vl_core + sha256 (host, ASan/UBSan). No sockets, deterministic clock and RNG.
#include "../core/sha256.h"
#include "../core/vl_core.h"
#include "../core/simdiag_data.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t clk = 1;
static uint32_t rs = 0x12345678;
static vl_store disk;
static int saves, fail_save;
static uint64_t now_ms(void *c) { (void)c; return clk; }
static void rnd(void *c, uint8_t *o, size_t n) {
    (void)c;
    for (size_t i = 0; i < n; i++) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; o[i] = (uint8_t)rs; }
}
static bool save(void *c, const vl_store *s) { (void)c; if (fail_save) return false; disk = *s; saves++; return true; }
static void live(void *c, vl_live *L) { (void)c; L->usb_vbus = true; L->usb_vbus_mv = 5010; L->vehicle_isolated = true; L->power_source = "usb"; }
static const char *const hosts[] = {"192.168.7.1", "192.168.4.1", NULL};
static const vl_platform P = {now_ms, rnd, save, live, NULL, "VCI-TEST01", "test", "build", "pcb", hosts};

static void tohex(const uint8_t *b, size_t n, char *o) { for (size_t i = 0; i < n; i++) snprintf(o + 2 * i, 3, "%02x", b[i]); }

static int call(vl_ctx *c, const char *m, const char *path, const char *auth, const char *body, vl_link l, vl_resp *r) {
    vl_req q = {m, path, l == VL_LINK_USB ? "192.168.7.1" : "192.168.4.1", auth, body, body ? strlen(body) : 0, l};
    return vl_handle(c, &q, r);
}

static bool jstr(const char *js, const char *key, char *out, size_t cap) {
    char pat[64];
    snprintf(pat, sizeof pat, "\"%s\":\"", key);
    const char *p = strstr(js, pat);
    if (!p) return false;
    p += strlen(pat);
    size_t i = 0;
    while (p[i] && p[i] != '"' && i + 1 < cap) { out[i] = p[i]; i++; }
    out[i] = 0;
    return true;
}

// Client side of VCI-PAIR-1, written independently of the server code path.
static int pair(vl_ctx *c, const char *pin, vl_link l, char tok[33]) {
    static vl_resp r;
    assert(call(c, "POST", "/api/pair/begin", NULL, "{}", l, &r) == 200 || r.status == 429);
    if (r.status == 429) return 429;
    char nonce[40], salt[40], dev[32], body[512], msg[200];
    assert(jstr(r.body, "nonce", nonce, sizeof nonce) && jstr(r.body, "salt", salt, sizeof salt) && jstr(r.body, "device", dev, sizeof dev));
    uint8_t sb[16], k[32], pr[32], cb[16];
    for (int i = 0; i < 16; i++) { unsigned v; sscanf(salt + 2 * i, "%2x", &v); sb[i] = (uint8_t)v; }
    vl_hmac_sha256(pin, strlen(pin), sb, 16, k);
    rnd(NULL, cb, 16);
    char cn[33], ph[65];
    tohex(cb, 16, cn);
    snprintf(msg, sizeof msg, "VCI-PAIR-1|%s|%s|%s", dev, nonce, cn);
    vl_hmac_sha256(k, 32, msg, strlen(msg), pr);
    tohex(pr, 32, ph);
    snprintf(body, sizeof body, "{\"nonce\":\"%s\",\"cnonce\":\"%s\",\"proof\":\"%s\",\"label\":\"unit<test>\"}", nonce, cn, ph);
    int s = call(c, "POST", "/api/pair/finish", NULL, body, l, &r);
    if (s == 200) {
        assert(jstr(r.body, "token", tok, 33) && strlen(tok) == 32);
        char sp[80], want[65];
        uint8_t w[32];
        assert(jstr(r.body, "server_proof", sp, sizeof sp));
        snprintf(msg, sizeof msg, "VCI-PAIR-1-S|%s|%s|%s", dev, nonce, cn);
        vl_hmac_sha256(k, 32, msg, strlen(msg), w);
        tohex(w, 32, want);
        assert(!strcmp(sp, want)); // mutual: the box proved it knows the PIN too
    }
    return s;
}

int main(void) {
    // FIPS 180-4 / RFC 4231 vectors
    uint8_t d[32];
    char h[65];
    vl_sha256("abc", 3, d); tohex(d, 32, h);
    assert(!strcmp(h, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    vl_sha256("", 0, d); tohex(d, 32, h);
    assert(!strcmp(h, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    {
        static char m[1000001];
        memset(m, 'a', 1000000);
        vl_sha256(m, 1000000, d); tohex(d, 32, h);
        assert(!strcmp(h, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"));
    }
    vl_hmac_sha256("Jefe", 4, "what do ya want for nothing?", 28, d); tohex(d, 32, h);
    assert(!strcmp(h, "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"));
    uint8_t key131[131];
    memset(key131, 0xaa, sizeof key131);
    vl_hmac_sha256(key131, 131, "Test Using Larger Than Block-Size Key - Hash Key First", 54, d); tohex(d, 32, h);
    assert(!strcmp(h, "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54"));
    int checks = 5;

    static vl_ctx c;
    static vl_resp r;
    assert(vl_init(&c, &P, NULL) && saves == 1 && strlen(c.st.pin) == 8);
    char pin[9];
    strcpy(pin, c.st.pin);
    // Unpaired: hello works, protected endpoints refuse.
    assert(call(&c, "GET", "/api/hello", NULL, NULL, VL_LINK_USB, &r) == 200 && strstr(r.body, "\"paired\":false") && strstr(r.body, "\"link\":\"usb\""));
    assert(!strstr(r.body, pin)); // PIN never leaves the box
    assert(call(&c, "GET", "/api/status", NULL, NULL, VL_LINK_USB, &r) == 401);
    assert(call(&c, "GET", "/api/sim", "Bearer 00000000000000000000000000000000", NULL, VL_LINK_WIFI, &r) == 401);
    // Fixed refusals regardless of pairing.
    assert(call(&c, "POST", "/api/vehicle/can/send", NULL, "{}", VL_LINK_USB, &r) == 403);
    assert(call(&c, "POST", "/api/fw", NULL, "{}", VL_LINK_WIFI, &r) == 403);
    // DNS-rebinding guard.
    vl_req bad = {"GET", "/api/hello", "evil.example:80", NULL, NULL, 0, VL_LINK_WIFI};
    assert(vl_handle(&c, &bad, &r) == 403);
    bad.host = NULL;
    assert(vl_handle(&c, &bad, &r) == 403);
    checks += 7;
    // Pair on USB, use on both links.
    char tok[33], auth[64];
    assert(pair(&c, pin, VL_LINK_USB, tok) == 200);
    snprintf(auth, sizeof auth, "Bearer %s", tok);
    assert(call(&c, "GET", "/api/status", auth, NULL, VL_LINK_USB, &r) == 200 && strstr(r.body, "\"bridge\":false") && strstr(r.body, "\"link\":\"usb\""));
    assert(call(&c, "GET", "/api/status", auth, NULL, VL_LINK_WIFI, &r) == 200 && strstr(r.body, "\"link\":\"wifi\""));
    assert(!strstr(r.body, pin) && !strstr(r.body, tok));
    for (int i = 0; i < VL_SLOTS; i++) if (disk.slot[i].used) assert(!memcmp(disk.slot[i].label, "unit_test_", 10)); // sanitized
    // Persisted store contains no raw token.
    assert(!memmem(&disk, sizeof disk, tok, 32));
    checks += 5;
    // SIM data equals the generated dataset at index uptime_s % N.
    for (uint64_t t = 0; t < 130; t += 7) {
        clk = t * 1000 + 3;
        assert(call(&c, "GET", "/api/sim", auth, NULL, VL_LINK_WIFI, &r) == 200);
        char want[64];
        const simdiag_live *s = &SIMDIAG_LIVE[t % SIMDIAG_N];
        snprintf(want, sizeof want, "\"live\":{\"rpm\":%u,\"coolant_c\":%u,\"battery_cv\":%u}", s->rpm, s->coolant_c, s->battery_cv);
        assert(strstr(r.body, want) && strstr(r.body, "\"simulated\":true") && strstr(r.body, SIMDIAG_SHA));
        checks++;
    }
    // Reboot: reload persisted store, same token still valid; challenges do not survive.
    static vl_ctx c2;
    vl_store copy = disk;
    assert(!vl_init(&c2, &P, &copy));
    assert(call(&c2, "GET", "/api/status", auth, NULL, VL_LINK_WIFI, &r) == 200);
    checks++;
    // Wrong PIN: 5 free failures, then exponential lockout that survives a reboot.
    char t2[33];
    for (int i = 0; i < VL_FREE_FAILS - 1; i++) assert(pair(&c2, "00000000", VL_LINK_WIFI, t2) == 403);
    assert(pair(&c2, "99999999", VL_LINK_WIFI, t2) == 403 && strstr(r.body, "") );
    assert(c2.st.fails == VL_FREE_FAILS && c2.lock_until == clk + VL_LOCK_BASE_MS);
    assert(pair(&c2, pin, VL_LINK_WIFI, t2) == 429); // locked even with the right PIN
    static vl_ctx c3;
    copy = disk;
    assert(!vl_init(&c3, &P, &copy) && c3.lock_until == clk + VL_LOCK_BASE_MS); // power cycle does not reset
    clk += VL_LOCK_BASE_MS;
    assert(pair(&c3, "11111111", VL_LINK_WIFI, t2) == 403 && c3.lock_until == clk + 2 * VL_LOCK_BASE_MS);
    clk += 2 * VL_LOCK_BASE_MS;
    assert(pair(&c3, pin, VL_LINK_WIFI, t2) == 200 && c3.st.fails == 0); // success resets the counter
    checks += 6;
    // Lockout cap.
    c3.st.fails = 40;
    clk += 1;
    assert(pair(&c3, pin, VL_LINK_WIFI, t2) == 200);
    c3.st.fails = 60; c3.lock_until = 0;
    assert(pair(&c3, "12121212", VL_LINK_WIFI, t2) == 403 && c3.lock_until - clk == VL_LOCK_MAX_MS);
    checks += 2;
    // Challenge: single use and expiry.
    static vl_ctx c4;
    assert(vl_init(&c4, &P, NULL));
    strcpy(pin, c4.st.pin);
    assert(call(&c4, "POST", "/api/pair/begin", NULL, "{}", VL_LINK_USB, &r) == 200);
    char nonce[40];
    jstr(r.body, "nonce", nonce, sizeof nonce);
    char body[300];
    snprintf(body, sizeof body, "{\"nonce\":\"%s\",\"cnonce\":\"%032d\",\"proof\":\"%064d\"}", nonce, 0, 0);
    assert(call(&c4, "POST", "/api/pair/finish", NULL, body, VL_LINK_USB, &r) == 403);
    assert(call(&c4, "POST", "/api/pair/finish", NULL, body, VL_LINK_USB, &r) == 410); // replay refused
    assert(call(&c4, "POST", "/api/pair/begin", NULL, "{}", VL_LINK_USB, &r) == 200);
    jstr(r.body, "nonce", nonce, sizeof nonce);
    clk += VL_CHALLENGE_MS;
    snprintf(body, sizeof body, "{\"nonce\":\"%s\",\"cnonce\":\"%032d\",\"proof\":\"%064d\"}", nonce, 0, 0);
    assert(call(&c4, "POST", "/api/pair/finish", NULL, body, VL_LINK_USB, &r) == 410);
    checks += 3;
    // Slots: 9th pairing replaces the oldest; logout revokes only its own token.
    char toks[VL_SLOTS + 1][33];
    for (int i = 0; i <= VL_SLOTS; i++) assert(pair(&c4, pin, VL_LINK_USB, toks[i]) == 200);
    snprintf(auth, sizeof auth, "Bearer %s", toks[0]);
    assert(call(&c4, "GET", "/api/status", auth, NULL, VL_LINK_USB, &r) == 401);
    snprintf(auth, sizeof auth, "Bearer %s", toks[1]);
    assert(call(&c4, "POST", "/api/logout", auth, "{}", VL_LINK_USB, &r) == 200);
    assert(call(&c4, "GET", "/api/status", auth, NULL, VL_LINK_USB, &r) == 401);
    snprintf(auth, sizeof auth, "Bearer %s", toks[2]);
    assert(call(&c4, "GET", "/api/status", auth, NULL, VL_LINK_USB, &r) == 200);
    // Store failure during pairing yields no token.
    fail_save = 1;
    assert(pair(&c4, pin, VL_LINK_USB, t2) == 500);
    fail_save = 0;
    vl_revoke_all(&c4);
    assert(call(&c4, "GET", "/api/status", auth, NULL, VL_LINK_USB, &r) == 401);
    checks += 6;
    // Corrupted store is rejected and replaced with a fresh identity.
    copy = disk;
    copy.pin[3] = 'x';
    static vl_ctx c5;
    assert(vl_init(&c5, &P, &copy));
    copy = disk; copy.version = 99;
    assert(vl_init(&c5, &P, &copy));
    checks += 2;
    // Method / path errors.
    assert(call(&c5, "POST", "/api/hello", NULL, NULL, VL_LINK_USB, &r) == 405);
    assert(call(&c5, "GET", "/api/pair/begin", NULL, NULL, VL_LINK_USB, &r) == 405);
    assert(call(&c5, "GET", "/api/nothing", NULL, NULL, VL_LINK_USB, &r) == 404);
    assert(call(&c5, "POST", "/api/pair/finish", NULL, "{\"nonce\":\"zz\"}", VL_LINK_USB, &r) == 400);
    checks += 4;
    // Fuzz: random and mutated bodies/headers must never crash (ASan/UBSan) and never yield 200 on finish.
    unsigned fuzz200 = 0;
    for (int i = 0; i < 200000; i++) {
        char fb[600];
        size_t n = (size_t)(rs % 590);
        rnd(NULL, (uint8_t *)fb, n);
        if (i & 1) {
            int k = snprintf(fb, sizeof fb, "{\"nonce\":\"%s\",\"cnonce\":\"0123456789abcdef0123456789abcdef\",\"proof\":\"", nonce);
            if (n < (size_t)k) n = (size_t)k;
            for (size_t j = (size_t)k; j < n; j++) { rs = rs * 1103515245u + 12345u; fb[j] = "0123456789abcdef\"\\:{} \x01"[(rs >> 16) % 24]; }
            if (!rs) rs = 1;
        }
        vl_req q = {"POST", (i % 3) ? "/api/pair/finish" : "/api/pair/begin", "192.168.4.1", (i % 5) ? fb : NULL, fb, n, (vl_link)(i & 1)};
        char authbuf[64];
        if (i % 5 == 0) { snprintf(authbuf, sizeof authbuf, "Bearer %.*s", (int)(n < 40 ? n : 40), fb); q.auth = authbuf; q.path = "/api/status"; q.method = "GET"; }
        c5.lock_until = 0;
        int s = vl_handle(&c5, &q, &r);
        if (s == 200 && !strcmp(q.path, "/api/pair/finish")) fuzz200++;
        assert(r.len < VL_BODY_MAX);
    }
    assert(fuzz200 == 0);
    checks++;
    printf("PASS vl_core %d checks (SHA-256/HMAC vectors, pairing, lockout persistence, replay, slots, refusals, SIMDIAG-1 %s, 200000 fuzz cases)\n",
           checks, SIMDIAG_SHA);
    return 0;
}
