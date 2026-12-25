// Host simulator of the box's two host links. SIMULATION ONLY: no USB, no Wi-Fi radio.
// Each link is one TCP listener on 127.0.0.1 so the browser/UI and the API client can exercise the
// same vl_core code the firmware links. Link "unplug" closes that listener and every connection
// that arrived on it; "reboot" is killing and restarting the process (state file = NVS).
//   vl_hostd --usb 18071 --wifi 18041 --state DIR/state.bin --ui ../ui/index.html [--device VCI-SIM001]
//   kill -USR1 <pid>   toggle USB link (unplug / replug)
//   kill -USR2 <pid>   toggle Wi-Fi link (AP down / up)
// hostlink-0.4.0 vehicle link (SIMULATED car, host/sim_car.c):
//   --car bmw|obd|none   simulated vehicle on CAN A (default none)      --adapter bench|bmw_f|obd2|tesla_x181|tesla_eth|gm_x84|none
//   --accept 0|1|2       unit acceptance level (vcid)                   --bench-unlock   console 'bench on' given this boot
//   --elm PORT / --slcan PORT   ELM327 and SLCAN TCP listeners (127.0.0.1)
//   kill -HUP <pid>      unplug / replug the vehicle adapter (ID and battery)
// Prints "READY usb=<port|off> wifi=<port|off> pin=<PIN>" once listening (PIN only because this is
// a simulator; the firmware never prints the PIN on a host link).
#include "../core/vl_core.h"
#include "../core/vl_policy.h"
#include "../core/vl_vehicle.h"
#include "sim_car.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define MAXC 32
#define RQMAX 8192

typedef struct { int fd; vl_link link; size_t n; uint64_t t0; char buf[RQMAX + 1]; } conn;

static const char *state_path;
static unsigned boot_count;
static unsigned prot_mv; // simulated vehicle-side protected rail (0 = no vehicle supply)
static int port[VL_LINK_N];
static int lfd[VL_LINK_N] = {-1, -1};
static volatile sig_atomic_t toggle[VL_LINK_N], adapter_toggle;
static vl_veh veh;
static sim_car car;
static bool car_on, adapter_in = true;
static vl_pf adapter = VL_PF_NONE;
static int elm_port, slcan_port, elm_l = -1, slcan_l = -1, elm_c = -1, slcan_c = -1;
static uint64_t sim_t;
static conn cs[MAXC];
static char *ui;
static size_t ui_len;
static char hostbuf[VL_LINK_N * 2][32];
static const char *hosts[VL_LINK_N * 2 + 1];

static uint64_t now_ms(void *ctx) {
    (void)ctx;
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    static uint64_t base;
    uint64_t v = (uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u;
    if (!base) base = v - 1;
    return v - base; // "since boot" like esp_timer
}

static void rnd(void *ctx, uint8_t *o, size_t n) {
    (void)ctx;
    arc4random_buf(o, n);
}

static bool save(void *ctx, const vl_store *s) {
    (void)ctx;
    char tmp[1024];
    snprintf(tmp, sizeof tmp, "%s.tmp", state_path);
    FILE *f = fopen(tmp, "wb");
    if (!f) return false;
    bool ok = fwrite(s, sizeof *s, 1, f) == 1;
    ok = (fflush(f) == 0) && ok;
    fsync(fileno(f));
    fclose(f);
    return ok && rename(tmp, state_path) == 0; // atomic replace, like an NVS commit
}

static void live(void *ctx, vl_live *L) {
    (void)ctx;
    L->usb_vbus = lfd[VL_LINK_USB] >= 0;
    L->usb_vbus_mv = L->usb_vbus ? 5000 : 0;
    L->usb_mounted = L->usb_vbus;
    L->usb_net_up = L->usb_vbus;
    L->wifi_ap_up = lfd[VL_LINK_WIFI] >= 0;
    L->wifi_ssid = "VCI-SIM001 (simulated)";
    L->wifi_clients = 0;
    L->prot_mv = prot_mv;
    L->power_source = prot_mv > 7530 ? "both (vehicle priority, simulated)" : "usb (simulated)";
    L->boot_count = boot_count;
    L->vehicle_isolated = !veh.sess.active;
    vl_pwr_out pw = vl_power_policy((vl_pwr_in){L->usb_vbus, L->usb_mounted, prot_mv > 7530, veh.hw.phy_reset_n});
    L->power_policy = pw.reason; L->softap_allowed = pw.softap_allowed; L->wifi_max_dbm = pw.wifi_max_dbm < 15 ? pw.wifi_max_dbm : 15;
    L->pin8_mv = veh.s.pin8_mv; L->act_state = vl_act_state_name(veh.act.st); L->act_fault = vl_act_fault_name(veh.act.fault);
}

static void on_sig(int s) { if (s == SIGHUP) adapter_toggle = 1; else toggle[s == SIGUSR1 ? VL_LINK_USB : VL_LINK_WIFI] = 1; }

static int listen_on(int p) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons((uint16_t)p)};
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(fd, (struct sockaddr *)&a, sizeof a) || listen(fd, 16)) { perror("listen"); close(fd); return -1; }
    fcntl(fd, F_SETFL, O_NONBLOCK);
    return fd;
}

static void drop(conn *c) { if (c->fd >= 0) close(c->fd); c->fd = -1; c->n = 0; }

static void link_set(vl_link l, bool up) {
    if (up && lfd[l] < 0 && port[l]) lfd[l] = listen_on(port[l]);
    if (!up && lfd[l] >= 0) {
        close(lfd[l]);
        lfd[l] = -1;
        for (int i = 0; i < MAXC; i++) if (cs[i].fd >= 0 && cs[i].link == l) drop(&cs[i]);
    }
    fprintf(stderr, "LINK %s %s\n", vl_link_name(l), lfd[l] >= 0 ? "up" : "down");
}

static const char *reason(int s) {
    switch (s) {
    case 200: return "OK"; case 400: return "Bad Request"; case 401: return "Unauthorized"; case 403: return "Forbidden";
    case 404: return "Not Found"; case 405: return "Method Not Allowed"; case 410: return "Gone"; case 413: return "Payload Too Large";
    case 429: return "Too Many Requests"; default: return "Error";
    }
}

static void send_all(int fd, const char *p, size_t n) {
    while (n) { ssize_t k = send(fd, p, n, 0); if (k <= 0) return; p += k; n -= (size_t)k; }
}

static void respond(int fd, int status, const char *type, const char *body, size_t len) {
    char h[640];
    int n = snprintf(h, sizeof h,
        "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nCache-Control: no-store\r\n"
        "X-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nReferrer-Policy: no-referrer\r\n"
        "Content-Security-Policy: default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; img-src data:\r\n"
        "Connection: close\r\n\r\n", status, reason(status), type, len);
    send_all(fd, h, (size_t)n);
    send_all(fd, body, len);
}

// Header value (case-insensitive name) copied into out.
static bool header(const char *req, const char *name, char *out, size_t cap) {
    size_t nl = strlen(name);
    for (const char *p = strstr(req, "\r\n"); p && p[2] && !(p[2] == '\r' && p[3] == '\n'); p = strstr(p + 2, "\r\n")) {
        const char *l = p + 2;
        if (strncasecmp(l, name, nl) == 0 && l[nl] == ':') {
            l += nl + 1;
            while (*l == ' ') l++;
            size_t o = 0;
            while (*l && *l != '\r' && o + 1 < cap) out[o++] = *l++;
            out[o] = 0;
            return true;
        }
    }
    return false;
}

static vl_ctx core;

// Returns true when the request is complete and has been answered.
static bool serve(conn *c) {
    c->buf[c->n] = 0;
    char *end = strstr(c->buf, "\r\n\r\n");
    if (!end) { if (c->n >= RQMAX) { respond(c->fd, 413, "text/plain", "", 0); return true; } return false; }
    char clen[16] = "0", host[64], auth[128], method[8], path[256];
    size_t hl = (size_t)(end - c->buf) + 4;
    long bl = header(c->buf, "Content-Length", clen, sizeof clen) ? strtol(clen, NULL, 10) : 0;
    if (bl < 0 || bl > 2048) { respond(c->fd, 413, "text/plain", "", 0); return true; }
    if (c->n < hl + (size_t)bl) return false;
    if (sscanf(c->buf, "%7s %255s", method, path) != 2) { respond(c->fd, 400, "text/plain", "", 0); return true; }
    char *q = strchr(path, '?');
    if (q) *q = 0;
    bool has_host = header(c->buf, "Host", host, sizeof host);
    bool has_auth = header(c->buf, "Authorization", auth, sizeof auth);
    if (strncmp(path, "/api/", 5) != 0) {
        if (!vl_host_allowed(&core, has_host ? host : NULL)) { respond(c->fd, 403, "text/plain", "bad host", 8); return true; }
        if (strcmp(method, "GET") || (strcmp(path, "/") && strcmp(path, "/index.html"))) { respond(c->fd, 404, "text/plain", "not found", 9); return true; }
        respond(c->fd, 200, "text/html; charset=utf-8", ui, ui_len);
        return true;
    }
    static vl_resp rs;
    vl_req rq = {.method = method, .path = path, .host = has_host ? host : NULL, .auth = has_auth ? auth : NULL,
                 .body = c->buf + hl, .body_len = (size_t)bl, .link = c->link};
    vl_handle(&core, &rq, &rs);
    respond(c->fd, rs.status, rs.type, rs.body, rs.len);
    fprintf(stderr, "REQ %s %s %s -> %d\n", vl_link_name(c->link), method, path, rs.status);
    return true;
}

// ---------- simulated vehicle side (hostlink-0.4.0) ----------
static uint8_t accept_level;
static bool bench_unlock;
static int k_init_due = -1;
static bool p_can(void *ctx, uint8_t ch, const vl_frame *f) { (void)ctx; if (car_on && ch == 0 && adapter_in) sim_rx(&car, f, sim_t); return true; }
static bool p_k(void *ctx, const uint8_t *b, size_t n) { (void)ctx; if (car_on && adapter_in) sim_k_rx(&car, b, n); return true; }
static bool p_kinit(void *ctx, uint8_t kind, uint8_t addr) { (void)ctx; (void)kind; (void)addr; k_init_due = (int)sim_t + 400; return car_on && sim_k_init(&car); }

static void vehicle_tick(void) {
    uint64_t t = now_ms(NULL);
    while (sim_t < t) {
        sim_t++;
        if (car_on) {
            sim_step(&car, sim_t);
            vl_frame f;
            while (sim_pop(&car, &f)) if (adapter_in) vl_veh_can_rx(&veh, 0, &f);
            uint8_t kb[64];
            size_t kn = sim_k_take(&car, kb, sizeof kb);
            if (kn && adapter_in) vl_veh_k_rx(&veh, kb, kn);
        }
        if (k_init_due >= 0 && (int)sim_t >= k_init_due) { k_init_due = -1; vl_veh_k_init_done(&veh, car_on); }
        if (sim_t % 10) continue;
        const vl_profile *pp = vl_profile_get(adapter);
        bool in = adapter_in && adapter != VL_PF_NONE;
        double vb = (prot_mv + 700) / 1000.0;
        veh.s.prot_mv = adapter_in ? (int32_t)prot_mv : 0;
        veh.s.id_mv = in && prot_mv ? (int32_t)(vb * 10000.0 / (pp->rid_ohm + 110000.0) * 1000.0) : 0;
        veh.s.pwr_car = adapter_in && prot_mv > 7530;
        veh.s.usb_present = veh.s.usb_mounted = lfd[VL_LINK_USB] >= 0;
        veh.s.wifi_clients = lfd[VL_LINK_WIFI] >= 0 ? 1 : 0;
        veh.s.elm_client = elm_c >= 0;
        veh.s.slcan_client = slcan_c >= 0;
        // pin 8 readback follows the simulated activation output (vehicle input ~1 kOhm, battery 12.6 V)
        veh.s.pin8_mv = veh.act_drive ? (int32_t)(prot_mv * 0.6) : 0;
        vl_veh_step(&veh, sim_t, 10);
    }
}

// one client per TCP service; bytes in -> engine, engine output -> client
static void tcp_side(int *l, int *c, bool is_elm) {
    if (*l < 0) return;
    if (*c < 0) { int fd = accept(*l, NULL, NULL); if (fd >= 0) { fcntl(fd, F_SETFL, O_NONBLOCK); *c = fd; fprintf(stderr, "%s client\n", is_elm ? "ELM" : "SLCAN"); } return; }
    char b[512];
    ssize_t k = recv(*c, b, sizeof b, 0);
    if (k == 0 || (k < 0 && errno != EAGAIN && errno != EWOULDBLOCK)) { close(*c); *c = -1; return; }
    if (k > 0) { if (is_elm) vl_veh_elm_in(&veh, b, (size_t)k); else vl_veh_slcan_in(&veh, b, (size_t)k); }
    size_t n = is_elm ? vl_veh_elm_out(&veh, b, sizeof b) : vl_veh_slcan_out(&veh, b, sizeof b);
    if (n) send_all(*c, b, n);
}

int main(int argc, char **argv) {
    const char *ui_path = NULL, *dev = "VCI-SIM001";
    for (int i = 1; i + 1 < argc; i += 2) {
        if (!strcmp(argv[i], "--usb")) port[VL_LINK_USB] = atoi(argv[i + 1]);
        else if (!strcmp(argv[i], "--wifi")) port[VL_LINK_WIFI] = atoi(argv[i + 1]);
        else if (!strcmp(argv[i], "--state")) state_path = argv[i + 1];
        else if (!strcmp(argv[i], "--ui")) ui_path = argv[i + 1];
        else if (!strcmp(argv[i], "--device")) dev = argv[i + 1];
        else if (!strcmp(argv[i], "--prot-mv")) prot_mv = (unsigned)atoi(argv[i + 1]);
        else if (!strcmp(argv[i], "--car")) { car_on = strcmp(argv[i + 1], "none") != 0; sim_init(&car, !strcmp(argv[i + 1], "obd") ? SIM_OBD : SIM_BMW); }
        else if (!strcmp(argv[i], "--adapter")) { adapter = VL_PF_NONE; for (int k = 1; k < VL_PF_N; k++) if (!strcmp(vl_profile_get((vl_pf)k)->key, argv[i + 1])) adapter = (vl_pf)k; }
        else if (!strcmp(argv[i], "--accept")) accept_level = (uint8_t)atoi(argv[i + 1]);
        else if (!strcmp(argv[i], "--bench-unlock")) { bench_unlock = true; i--; }
        else if (!strcmp(argv[i], "--elm")) elm_port = atoi(argv[i + 1]);
        else if (!strcmp(argv[i], "--slcan")) slcan_port = atoi(argv[i + 1]);
        else { fprintf(stderr, "unknown %s\n", argv[i]); return 2; }
    }
    if (!state_path || !ui_path || (!port[0] && !port[1])) { fprintf(stderr, "usage: see header\n"); return 2; }
    FILE *f = fopen(ui_path, "rb");
    if (!f) { perror(ui_path); return 2; }
    fseek(f, 0, SEEK_END); ui_len = (size_t)ftell(f); rewind(f);
    ui = malloc(ui_len + 1);
    if (!ui || fread(ui, 1, ui_len, f) != ui_len) return 2;
    fclose(f);
    // Boot counter, like the firmware's NVS "boot" key.
    char bp[1024];
    snprintf(bp, sizeof bp, "%s.boot", state_path);
    f = fopen(bp, "r");
    if (f) { if (fscanf(f, "%u", &boot_count) != 1) boot_count = 0; fclose(f); }
    boot_count++;
    f = fopen(bp, "w");
    if (f) { fprintf(f, "%u\n", boot_count); fclose(f); }
    vl_store st, *ld = NULL;
    f = fopen(state_path, "rb");
    if (f) { if (fread(&st, sizeof st, 1, f) == 1) ld = &st; fclose(f); }
    int h = 0;
    for (int l = 0; l < VL_LINK_N; l++) if (port[l]) {
        snprintf(hostbuf[h], sizeof hostbuf[h], "127.0.0.1:%d", port[l]); hosts[h] = hostbuf[h]; h++;
        snprintf(hostbuf[h], sizeof hostbuf[h], "localhost:%d", port[l]); hosts[h] = hostbuf[h]; h++;
    }
    hosts[h] = NULL;
    vl_platform p = {.now_ms = now_ms, .random = rnd, .save = save, .live = live, .device_id = dev,
                     .fw_version = "hostlink-0.4.0-hostsim", .build_id = VL_BUILD_ID,
                     .pcb_sha = "5871a0f9b78a256f4f65ef38fb7e49382c4a61bfd7fc2958dbde2ad20ca8f488", .hosts = hosts};
    bool fresh = vl_init(&core, &p, ld);
    const vl_vplat vp = {p_can, p_k, p_kinit, NULL};
    vl_veh_init(&veh, &vp, accept_level);
    veh.bench_unlocked = bench_unlock;
    core.veh = &veh;
    if (car_on && !prot_mv) prot_mv = 11900;
    if (elm_port) elm_l = listen_on(elm_port);
    if (slcan_port) slcan_l = listen_on(slcan_port);
    signal(SIGPIPE, SIG_IGN);
    signal(SIGUSR1, on_sig);
    signal(SIGUSR2, on_sig);
    signal(SIGHUP, on_sig);
    for (int i = 0; i < MAXC; i++) cs[i].fd = -1;
    for (int l = 0; l < VL_LINK_N; l++) if (port[l]) link_set((vl_link)l, true);
    printf("READY usb=%d wifi=%d pin=%s fresh=%d boot=%u\n", lfd[0] >= 0 ? port[0] : 0, lfd[1] >= 0 ? port[1] : 0, core.st.pin, fresh, boot_count);
    fflush(stdout);
    for (;;) {
        for (int l = 0; l < VL_LINK_N; l++) if (toggle[l]) { toggle[l] = 0; link_set((vl_link)l, lfd[l] < 0); }
        if (adapter_toggle) { adapter_toggle = 0; adapter_in = !adapter_in; fprintf(stderr, "ADAPTER %s\n", adapter_in ? "in" : "out"); }
        vehicle_tick();
        tcp_side(&elm_l, &elm_c, true);
        tcp_side(&slcan_l, &slcan_c, false);
        struct pollfd pf[VL_LINK_N + MAXC];
        int map[VL_LINK_N + MAXC], n = 0;
        for (int l = 0; l < VL_LINK_N; l++) if (lfd[l] >= 0) { pf[n] = (struct pollfd){lfd[l], POLLIN, 0}; map[n++] = -1 - l; }
        for (int i = 0; i < MAXC; i++) if (cs[i].fd >= 0) { pf[n] = (struct pollfd){cs[i].fd, POLLIN, 0}; map[n++] = i; }
        int r = poll(pf, (nfds_t)n, 5);
        uint64_t t = now_ms(NULL);
        for (int i = 0; i < MAXC; i++) if (cs[i].fd >= 0 && t - cs[i].t0 > 5000) drop(&cs[i]); // slow client
        if (r <= 0) continue;
        for (int k = 0; k < n; k++) {
            if (!(pf[k].revents & (POLLIN | POLLHUP | POLLERR))) continue;
            if (map[k] < 0) {
                vl_link l = (vl_link)(-1 - map[k]);
                int fd = accept(pf[k].fd, NULL, NULL);
                if (fd < 0) continue;
                int slot = -1;
                for (int i = 0; i < MAXC && slot < 0; i++) if (cs[i].fd < 0) slot = i;
                if (slot < 0) { close(fd); continue; }
                cs[slot] = (conn){.fd = fd, .link = l, .n = 0, .t0 = t};
                continue;
            }
            conn *c = &cs[map[k]];
            if (c->fd < 0) continue;
            ssize_t got = recv(c->fd, c->buf + c->n, RQMAX - c->n, 0);
            if (got <= 0) { drop(c); continue; }
            c->n += (size_t)got;
            if (serve(c)) drop(c);
        }
    }
}
