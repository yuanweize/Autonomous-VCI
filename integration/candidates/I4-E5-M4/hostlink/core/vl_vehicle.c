// See vl_vehicle.h.
#include "vl_vehicle.h"
#include "vl_uds.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *vl_accept_name(uint8_t a) {
    return a >= VL_ACC_TRANSPORT ? "transport_validated" : a == VL_ACC_BENCH ? "bench_accepted" : "new_unit";
}

// ---------- transmit gate: the only path from any engine to the CAN hardware ----------
static bool gate_can(void *u, uint8_t ch, const vl_frame *f) {
    vl_veh *v = u;
    bool normal = ch == 0 ? v->hw.can_a == 2 : ch == 1 ? v->hw.can_b == 2 : false;
    bool ok = normal && (v->hw.tx_allowed || v->hw.raw_tx) && !v->hw.inhibit && f->len <= 64 && (f->fd ? vl_fd_len_valid(f->len) : f->len <= 8);
    if (ok && v->p.can_send(v->p.ctx, ch, f)) { v->tx[ch]++; return true; }
    v->tx_refused++;
    return false;
}
static bool gate_k(void *u, const uint8_t *b, size_t n) {
    vl_veh *v = u;
    if (!v->hw.kline || v->hw.k_block || !v->p.k_send) { v->tx_refused++; return false; }
    return v->p.k_send(v->p.ctx, b, n);
}
static bool gate_kinit(void *u, uint8_t kind, uint8_t addr) {
    vl_veh *v = u;
    if (!v->hw.kline || v->hw.k_block || !v->p.k_init) { v->tx_refused++; return false; }
    return v->p.k_init(v->p.ctx, kind, addr);
}
static int32_t batt(void *u) { vl_veh *v = u; return v->s.prot_mv > 0 ? v->s.prot_mv + VL_D2_DROP_MV : 0; }

void vl_veh_init(vl_veh *v, const vl_vplat *p, uint8_t accept) {
    memset(v, 0, sizeof *v);
    v->p = *p;
    v->accept = accept;
    v->io = (vl_vio){gate_can, gate_k, gate_kinit, batt, v};
    v->hw = vl_hw_safe();
    vl_br_init(&v->br);
    vl_job_init(&v->job, &v->io);
    v->sleep_idle_ms = VL_SLEEP_IDLE_MS;
}

static bool client_alive(const vl_veh *v) {
    switch (v->sess.req.mode) {
    case VL_M_ELM:
    case VL_M_SLCAN: {
        bool c = v->sess.req.mode == VL_M_ELM ? v->s.elm_client : v->s.slcan_client;
        return c || (!v->had_client && v->now - v->sess.started < VL_FIRST_CLIENT_MS) || v->now - v->last_renew < VL_API_PRESENCE_MS;
    }
    case VL_M_ENET: return v->sess.req.port == VL_BP_USB ? v->s.usb_mounted : v->s.wifi_clients > 0;
    default: return v->now - v->last_renew < VL_API_PRESENCE_MS || v->job.st == VL_JS_RUN;
    }
}

static vl_sess_in sess_in(const vl_veh *v, bool alive) {
    vl_sess_in in = {v->now, v->pf, v->s.prot_mv, v->s.pwr_car, v->s.usb_mounted, v->s.wifi_clients, alive, v->act.st, v->accept,
                     v->sess.active && v->s.bus_off[v->sess.req.can_ch & 1], v->bench_unlocked};
    return in;
}

vl_hw vl_veh_step(vl_veh *v, uint64_t now, uint32_t dt_ms) {
    v->now = now;
    vl_pf r = vl_profile_classify(v->s.id_mv, v->s.prot_mv, &v->ratio_ppm);
    v->pf = vl_pf_step(&v->pft, r, dt_ms);
    vl_sess_in in = sess_in(v, client_alive(v));
    v->hw = vl_sess_step(&v->sess, &in);
    const vl_profile *pp = vl_profile_get(v->sess.active ? v->sess.pf : v->pf);
    // activation interlock: request only from the supervisor, allowed only by an explicit pin-8 profile at level 2
    vl_act_in ai = {v->hw.act_request, pp->act8 && (!pp->vehicle || v->accept >= VL_ACC_TRANSPORT), v->s.pin8_mv, v->s.prot_mv, dt_ms, false};
    v->act_drive = vl_act_step(&v->act, &ai);
    vl_br_set(&v->br, v->hw.bridge, v->hw.bridge_port, now);
    // mode transitions: engines start with their session and are torn down with it
    uint8_t mode = v->sess.active ? v->sess.req.mode : 0;
    if (mode != v->prev_mode) {
        if (v->prev_mode == VL_M_DIAG) vl_job_abort(&v->job, v->sess.stop_reason ? v->sess.stop_reason : "session_ended");
        v->had_client = false;
        v->elm_on = mode == VL_M_ELM;
        v->slcan_on = mode == VL_M_SLCAN;
        if (v->elm_on) vl_elm_init(&v->elm, &v->io, v->sess.req.can_ch, v->hw.kline, v->sess.req.allow_maint);
        if (v->slcan_on) vl_slcan_init(&v->slcan, &v->io, v->sess.req.can_ch, v->sess.req.can_ch ? v->hw.can_b_bps : v->hw.can_a_bps, v->hw.raw_tx);
        v->prev_mode = mode;
    }
    if ((mode == VL_M_ELM && v->s.elm_client) || (mode == VL_M_SLCAN && v->s.slcan_client)) v->had_client = true;
    if (mode == VL_M_DIAG) vl_job_step(&v->job, now);
    if (v->elm_on) vl_elm_step(&v->elm, now);
    if (!v->hw.tx_allowed && v->job.st == VL_JS_RUN) vl_job_abort(&v->job, "tx_not_allowed");
    // parked-vehicle sleep
    if (v->s.elm_client || v->s.slcan_client || v->s.wifi_clients || v->s.usb_mounted) v->last_client = now;
    vl_sleep_in si = {now, v->sess.active, v->s.usb_present, v->s.pwr_car, v->s.wifi_clients, v->s.prot_mv, v->last_can_rx,
                      v->last_client, v->sleep_idle_ms};
    v->sleep_reason = vl_sleep_step(&v->sl, &si);
    return v->hw;
}

void vl_veh_can_rx(vl_veh *v, uint8_t ch, const vl_frame *f) {
    if (ch > 1) return;
    v->rx[ch]++;
    v->last_can_rx = v->now ? v->now : 1;
    if (v->sess.active && v->sess.req.mode == VL_M_DIAG) vl_job_rx(&v->job, ch, f, v->now);
    if (v->elm_on) vl_elm_rx(&v->elm, ch, f, v->now);
    if (v->slcan_on) vl_slcan_rx(&v->slcan, ch, f, v->now);
}
void vl_veh_k_rx(vl_veh *v, const uint8_t *b, size_t n) { if (v->elm_on) vl_elm_k_rx(&v->elm, b, n, v->now); }
void vl_veh_k_init_done(vl_veh *v, bool ok) { if (v->elm_on) vl_elm_k_init_done(&v->elm, ok, v->now); }
void vl_veh_elm_in(vl_veh *v, const char *b, size_t n) { if (v->elm_on) vl_elm_input(&v->elm, b, n, v->now); }
size_t vl_veh_elm_out(vl_veh *v, char *b, size_t cap) { return v->elm_on ? vl_elm_take(&v->elm, b, cap) : 0; }
void vl_veh_slcan_in(vl_veh *v, const char *b, size_t n) { if (v->slcan_on) vl_slcan_input(&v->slcan, b, n, v->now); }
size_t vl_veh_slcan_out(vl_veh *v, char *b, size_t cap) { return v->slcan_on ? vl_slcan_take(&v->slcan, b, cap) : 0; }

// ---------- minimal JSON field readers (flat objects from our own UI) ----------
static const char *jfind(const char *b, size_t n, const char *k) {
    char pat[40];
    snprintf(pat, sizeof pat, "\"%s\"", k);
    size_t pl = strlen(pat);
    for (size_t i = 0; i + pl <= n; i++)
        if (!memcmp(b + i, pat, pl)) {
            size_t j = i + pl;
            while (j < n && (b[j] == ' ' || b[j] == ':')) j++;
            return j < n ? b + j : NULL;
        }
    return NULL;
}
static bool jstr(const char *b, size_t n, const char *k, char *o, size_t cap) {
    const char *p = jfind(b, n, k);
    if (!p || *p != '"') return false;
    p++;
    size_t i = 0;
    while (p < b + n && *p != '"' && i + 1 < cap) {
        char c = *p++;
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == ' ')) return false;
        o[i++] = c;
    }
    o[i] = 0;
    return p < b + n && *p == '"';
}
static long jint(const char *b, size_t n, const char *k, long dflt) {
    const char *p = jfind(b, n, k);
    if (!p) return dflt;
    if (*p == '"') { char t[16]; if (!jstr(b, n, k, t, sizeof t)) return dflt; return strtol(t, NULL, 16); } // hex string
    char *e;
    long x = strtol(p, &e, 10);
    return e == p ? dflt : x;
}
static bool jbool(const char *b, size_t n, const char *k) { const char *p = jfind(b, n, k); return p && !strncmp(p, "true", 4); }

typedef struct { char *b; size_t cap, n; bool over; } wbuf;
static void w(wbuf *o, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void w(wbuf *o, const char *fmt, ...) {
    if (o->over) return;
    va_list ap;
    va_start(ap, fmt);
    int k = vsnprintf(o->b + o->n, o->cap - o->n, fmt, ap);
    va_end(ap);
    if (k < 0 || (size_t)k >= o->cap - o->n) { o->over = true; return; }
    o->n += (size_t)k;
}
#define TF(x) ((x) ? "true" : "false")

static const char *port_name(vl_bport p) { return p == VL_BP_USB ? "usb" : p == VL_BP_WIFI ? "wifi" : p == VL_BP_CAR ? "car" : "local"; }

static void modes_json(vl_veh *v, wbuf *o) {
    const vl_profile *p = vl_profile_get(v->pf);
    static const uint8_t M[] = {VL_M_LISTEN, VL_M_DIAG, VL_M_ELM, VL_M_SLCAN, VL_M_ENET};
    w(o, "[");
    bool first = true;
    for (unsigned i = 0; i < sizeof M; i++) {
        if (!(p->modes & M[i])) continue;
        for (int port = VL_BP_USB; port <= VL_BP_WIFI; port++) {
            if (M[i] != VL_M_ENET && port == VL_BP_WIFI) continue;
            vl_sess dry = v->sess;
            dry.active = false;
            vl_sess_req rq = {M[i], (vl_bport)port, 0, 0, true, false};
            vl_sess_in in = sess_in(v, true);
            const char *why = v->sess.active ? "session_active" : vl_sess_start(&dry, &rq, &in);
            w(o, "%s{\"mode\":\"%s\"%s%s%s,\"ok\":%s,\"reason\":\"%s\"}", first ? "" : ",", vl_mode_name(M[i]),
              M[i] == VL_M_ENET ? ",\"port\":\"" : "", M[i] == VL_M_ENET ? port_name((vl_bport)port) : "", M[i] == VL_M_ENET ? "\"" : "",
              TF(!why), why ? why : "ready");
            first = false;
        }
    }
    w(o, "]");
}

static void state_json(vl_veh *v, wbuf *o) {
    const vl_profile *p = vl_profile_get(v->pf);
    const vl_hw *h = &v->hw;
    w(o, "{\"profile\":{\"key\":\"%s\",\"name\":\"%s\",\"scope\":\"%s\",\"ratio_ppm\":%u,\"id_mv\":%d,"
         "\"can_a\":%s,\"can_b\":%s,\"kline\":%s,\"eth\":%s,\"act8\":%s},",
      p->key, p->name, p->scope, (unsigned)v->ratio_ppm, (int)v->s.id_mv, TF(p->can_a), TF(p->can_b), TF(p->kline), TF(p->eth), TF(p->act8));
    w(o, "\"battery_mv\":%d,\"prot_mv\":%d,\"vehicle_power\":%s,", (int)batt(v), (int)v->s.prot_mv, TF(v->s.pwr_car));
    w(o, "\"accept\":{\"level\":%u,\"name\":\"%s\",\"bench_unlocked\":%s},", v->accept, vl_accept_name(v->accept), TF(v->bench_unlocked));
    w(o, "\"session\":{\"active\":%s,\"mode\":\"%s\",\"port\":\"%s\",\"ch\":%u,\"bps\":%u,\"allow_maint\":%s,\"uptime_ms\":%llu,"
         "\"stop_reason\":\"%s\",\"starts\":%u,\"stops\":%u},",
      TF(v->sess.active), vl_mode_name(v->sess.active ? v->sess.req.mode : 0), port_name(v->sess.req.port), v->sess.req.can_ch,
      (unsigned)(v->sess.req.can_ch ? h->can_b_bps : h->can_a_bps), TF(v->sess.req.allow_maint),
      (unsigned long long)(v->sess.active ? v->now - v->sess.started : 0), v->sess.stop_reason ? v->sess.stop_reason : "",
      (unsigned)v->sess.starts, (unsigned)v->sess.stops);
    w(o, "\"hw\":{\"inhibit\":%s,\"k_block\":%s,\"stb_a\":%s,\"stb_b\":%s,\"phy_reset_n\":%s,\"watchdog\":%s,\"can_a\":%u,\"can_b\":%u,"
         "\"tx_allowed\":%s,\"raw_tx\":%s,\"bridge\":%s},",
      TF(h->inhibit), TF(h->k_block), TF(h->stb_a), TF(h->stb_b), TF(h->phy_reset_n), TF(h->wd_kick), h->can_a, h->can_b,
      TF(h->tx_allowed), TF(h->raw_tx), TF(h->bridge));
    w(o, "\"activation\":{\"requested\":%s,\"driven\":%s,\"state\":\"%s\",\"fault\":\"%s\",\"pin8_mv\":%d},", TF(h->act_request),
      TF(v->act_drive), vl_act_state_name(v->act.st), vl_act_fault_name(v->act.fault), (int)v->s.pin8_mv);
    w(o, "\"bridge\":{\"active\":%s,\"host\":\"%s\",\"to_car\":%u,\"to_host\":%u,\"to_box\":%u,\"dropped\":%u},", TF(v->br.active),
      port_name(v->br.host), (unsigned)v->br.fwd[VL_BP_CAR], (unsigned)(v->br.fwd[VL_BP_USB] + v->br.fwd[VL_BP_WIFI]),
      (unsigned)v->br.fwd[VL_BP_LOCAL], (unsigned)(v->br.drop_inactive + v->br.drop_type + v->br.drop_len + v->br.drop_src + v->br.drop_loop));
    w(o, "\"can\":{\"rx\":[%u,%u],\"tx\":[%u,%u],\"refused\":%u},", (unsigned)v->rx[0], (unsigned)v->rx[1], (unsigned)v->tx[0],
      (unsigned)v->tx[1], (unsigned)v->tx_refused);
    w(o, "\"elm\":{\"tcp\":%d,\"on\":%s,\"client\":%s,\"requests\":%u,\"blocked\":%u},", VL_ELM_PORT, TF(v->elm_on), TF(v->s.elm_client),
      (unsigned)v->elm.n_req, (unsigned)v->elm.n_blocked);
    w(o, "\"slcan\":{\"tcp\":%d,\"on\":%s,\"client\":%s,\"rx\":%u,\"tx\":%u,\"refused\":%u},", VL_SLCAN_PORT, TF(v->slcan_on),
      TF(v->s.slcan_client), (unsigned)v->slcan.rx, (unsigned)v->slcan.tx, (unsigned)v->slcan.refused);
    w(o, "\"sleep\":{\"pending\":%s,\"reason\":\"%s\"},\"modes\":", TF(v->sleep_reason), v->sleep_reason ? v->sleep_reason : "");
    modes_json(v, o);
    w(o, "}");
}

static void job_json(vl_veh *v, wbuf *o) {
    vl_job *j = &v->job;
    w(o, "{\"id\":%u,\"kind\":\"%s\",\"state\":\"%s\",\"error\":\"%s\",\"vin\":\"%s\",\"dtc_count\":%u,\"results\":[%.*s]}",
      (unsigned)j->id, vl_job_kind_name(j->kind), vl_job_state_name(j->st), j->err ? j->err : "", j->vin, j->ndtc, (int)j->olen, j->out);
}

static int reply(wbuf *o, int status, size_t *len) { *len = o->over ? 0 : o->n; if (o->over) { o->n = 0; o->over = false; w(o, "{\"error\":\"overflow\"}"); *len = o->n; return 500; } return status; }
static int err(wbuf *o, int status, const char *e, size_t *len) { o->n = 0; w(o, "{\"error\":\"%s\"}", e); *len = o->n; return status; }

int vl_veh_api(vl_veh *v, const char *m, const char *path, const char *b, size_t n, int link, char *out, size_t cap, size_t *len) {
    wbuf o = {out, cap, 0, false};
    bool get = !strcmp(m, "GET"), post = !strcmp(m, "POST");
    if (!b) { b = ""; n = 0; }
    if (!strcmp(path, "/api/vehicle")) { if (!get) return err(&o, 405, "method", len); state_json(v, &o); return reply(&o, 200, len); }
    if (!strcmp(path, "/api/vehicle/job") && get) { job_json(v, &o); return reply(&o, 200, len); }
    if (!post) return err(&o, strcmp(path, "/api/vehicle/session") && strcmp(path, "/api/vehicle/stop") && strcmp(path, "/api/vehicle/renew") &&
                                  strcmp(path, "/api/vehicle/job") && strcmp(path, "/api/vehicle/act/clear") ? 404 : 405,
                          "method_or_path", len);
    if (!strcmp(path, "/api/vehicle/session")) {
        char ms[16] = "", ps[8] = "";
        jstr(b, n, "mode", ms, sizeof ms);
        jstr(b, n, "port", ps, sizeof ps);
        vl_sess_req rq = {vl_mode_parse(ms), !strcmp(ps, "wifi") ? VL_BP_WIFI : !strcmp(ps, "usb") ? VL_BP_USB : (link ? VL_BP_WIFI : VL_BP_USB),
                          (uint8_t)jint(b, n, "ch", 0), (uint32_t)jint(b, n, "bps", 0), jbool(b, n, "confirm"), jbool(b, n, "allow_maint")};
        if (rq.can_bps && rq.can_bps != 500000 && rq.can_bps != 250000 && rq.can_bps != 125000 && rq.can_bps != 1000000)
            return err(&o, 400, "unsupported_bitrate", len);
        vl_sess_in in = sess_in(v, true);
        const char *why = vl_sess_start(&v->sess, &rq, &in);
        if (why) return err(&o, 409, why, len);
        v->last_renew = v->now;
        vl_veh_step(v, v->now, 0);   // apply at once so the reply shows the new state
        state_json(v, &o);
        return reply(&o, 200, len);
    }
    if (!strcmp(path, "/api/vehicle/stop")) { vl_sess_stop(&v->sess, "user_stop"); vl_veh_step(v, v->now, 0); state_json(v, &o); return reply(&o, 200, len); }
    if (!strcmp(path, "/api/vehicle/renew")) {
        if (!v->sess.active) return err(&o, 409, "no_session", len);
        v->last_renew = v->now;
        w(&o, "{\"renewed\":true,\"lease_ms\":%d}", VL_S_LEASE_MS);
        return reply(&o, 200, len);
    }
    if (!strcmp(path, "/api/vehicle/act/clear")) {
        if (v->hw.act_request) return err(&o, 409, "activation_requested", len);
        vl_act_in ai = {false, false, v->s.pin8_mv, v->s.prot_mv, 0, true};
        (void)vl_act_step(&v->act, &ai);
        w(&o, "{\"state\":\"%s\",\"fault\":\"%s\"}", vl_act_state_name(v->act.st), vl_act_fault_name(v->act.fault));
        return reply(&o, 200, len);
    }
    if (!strcmp(path, "/api/vehicle/job")) {
        if (!v->sess.active || v->sess.req.mode != VL_M_DIAG) return err(&o, 409, "start_a_diag_session_first", len);
        if (!v->hw.tx_allowed) return err(&o, 409, "tx_not_allowed", len);
        char ks[16] = "", arg[40] = "";
        jstr(b, n, "kind", ks, sizeof ks);
        jstr(b, n, "arg", arg, sizeof arg);
        vl_jkind k = vl_job_kind_parse(ks);
        if (k == VL_J_NONE) return err(&o, 400, "bad_kind", len);
        long ecu = jint(b, n, "ecu", -1);
        bool confirm = jbool(b, n, "confirm");   // per-job confirmation (UI dialog) for clearing fault memory
        const vl_profile *p = vl_profile_get(v->sess.pf);
        const char *why = vl_job_start(&v->job, k, v->sess.req.can_ch, p->addressing, (int)ecu, arg, confirm, v->now);
        if (why) return err(&o, 409, why, len);
        v->last_renew = v->now;
        job_json(v, &o);
        return reply(&o, 200, len);
    }
    return err(&o, 404, "not_found", len);
}
