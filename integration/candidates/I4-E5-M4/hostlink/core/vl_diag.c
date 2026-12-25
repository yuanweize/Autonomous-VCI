// See vl_diag.h.
#include "vl_diag.h"
#include "vl_uds.h"
#include <stdio.h>
#include <string.h>

static const char *const KN[VL_J_N] = {"none", "vin", "scan", "dtc", "clear", "obd_live", "obd_dtc", "obd_clear", "read"};
const char *vl_job_kind_name(vl_jkind k) { return (unsigned)k < VL_J_N ? KN[k] : "invalid"; }
vl_jkind vl_job_kind_parse(const char *s) {
    for (int i = 1; s && i < VL_J_N; i++) if (!strcmp(s, KN[i])) return (vl_jkind)i;
    return VL_J_NONE;
}
const char *vl_job_state_name(vl_jstate s) {
    static const char *const n[] = {"idle", "running", "done", "failed"};
    return (unsigned)s < 4 ? n[s] : "invalid";
}

void vl_job_init(vl_job *j, const vl_vio *io) { memset(j, 0, sizeof *j); j->io = *io; }

static void put(vl_job *j, const char *e, const char *rq, const char *rs, const char *text) {
    int k = snprintf(j->out + j->olen, sizeof j->out - j->olen, "%s{\"ecu\":\"%s\",\"req\":\"%s\",\"resp\":\"%s\",\"text\":\"%s\"}",
                     j->olen ? "," : "", e, rq, rs, text);
    if (k > 0 && (size_t)k < sizeof j->out - j->olen) j->olen += (size_t)k;
}
static void record(vl_job *j, uint8_t ecu, const uint8_t *req, size_t rl, const uint8_t *rsp, size_t n, const char *text) {
    char e[3], rq[40], rs[200];
    snprintf(e, sizeof e, "%02X", ecu);
    vl_hex_fmt(req, rl, rq, sizeof rq, false);
    if (rsp) vl_hex_fmt(rsp, n > 96 ? 96 : n, rs, sizeof rs, false); else strcpy(rs, "");
    put(j, e, rq, rs, text);
}

static bool add_step(vl_job *j, uint8_t ecu, const uint8_t *req, uint8_t n) {
    if (j->nsteps >= VL_J_STEPS || n > sizeof j->step[0].req) return false;
    vl_jstep *s = &j->step[j->nsteps++];
    s->ecu = ecu; memcpy(s->req, req, n); s->rlen = n;
    return true;
}

static vl_tp_cfg cfg_for(const vl_job *j, uint8_t ecu) {
    if (j->addressing == VL_ADDR_BMW_EXT) return vl_tp_cfg_bmw(ecu);
    return vl_tp_cfg_normal(0x7E0u + (ecu & 7), 0x7E8u + (ecu & 7), false);
}

static const char *plan(vl_job *j, int ecu, const char *arg, bool confirm) {
    bool bmw = j->addressing == VL_ADDR_BMW_EXT;
    uint8_t e = ecu >= 0 ? (uint8_t)ecu : (bmw ? 0x40 : 0);
    static const uint8_t VIN_UDS[] = {0x22, 0xF1, 0x90}, VIN_OBD[] = {0x09, 0x02}, DTC_UDS[] = {0x19, 0x02, 0x0C},
                         CLR_UDS[] = {0x14, 0xFF, 0xFF, 0xFF}, O3[] = {0x03}, O7[] = {0x07}, O4[] = {0x04};
    static const uint8_t PIDS[] = {0x0C, 0x05, 0x0D, 0x42, 0x0F, 0x11};
    switch (j->kind) {
    case VL_J_VIN:
        if (bmw) { add_step(j, ecu >= 0 ? e : 0x40, VIN_UDS, 3); if (ecu < 0) add_step(j, 0x10, VIN_UDS, 3); }
        else add_step(j, e, VIN_OBD, 2);
        return NULL;
    case VL_J_SCAN:
        j->scanning = true;
        return NULL;
    case VL_J_DTC:
        if (ecu < 0) { j->scanning = true; return NULL; }   // scan first, then each ECU found
        add_step(j, e, bmw ? DTC_UDS : O3, bmw ? 3 : 1);
        return NULL;
    case VL_J_CLEAR:
    case VL_J_OBD_CLEAR:
        if (!confirm) return "confirmation_required";
        if (j->kind == VL_J_CLEAR && ecu < 0) return "ecu_required";
        if (j->kind == VL_J_CLEAR) add_step(j, e, CLR_UDS, 4); else add_step(j, e, O4, 1);
        return NULL;
    case VL_J_OBD_DTC:
        add_step(j, e, O3, 1); add_step(j, e, O7, 1);
        return NULL;
    case VL_J_OBD_LIVE:
        for (unsigned i = 0; i < sizeof PIDS; i++) { uint8_t r[2] = {0x01, PIDS[i]}; add_step(j, e, r, 2); }
        return NULL;
    case VL_J_READ: {
        if (ecu < 0) return "ecu_required";
        uint8_t r[16];
        int n = vl_hex_parse(arg, r, sizeof r);
        if (n <= 0) return "bad_request_hex";
        vl_svc_class c = vl_svc_classify(r, (size_t)n);
        if (c == VL_SVC_BLOCKED) return "service_blocked_by_policy";
        if (c == VL_SVC_MAINT && !confirm) return "confirmation_required";
        add_step(j, e, r, (uint8_t)n);
        return NULL;
    }
    default:
        return "bad_kind";
    }
}

const char *vl_job_start(vl_job *j, vl_jkind k, uint8_t ch, vl_addr a, int ecu, const char *arg, bool confirm, uint64_t now) {
    if (j->st == VL_JS_RUN) return "job_running";
    if (a == VL_ADDR_NONE) return "profile_has_no_diagnosis";
    if (ecu > 0xFF) return "bad_ecu";
    if (a == VL_ADDR_OBD11 && ecu > 7) return "bad_ecu";
    uint32_t id = j->id + 1;
    vl_vio io = j->io;
    memset(j, 0, sizeof *j);
    j->io = io; j->id = id; j->kind = k; j->ch = ch; j->addressing = a;
    const char *why = plan(j, ecu, arg, confirm);
    if (why) { j->st = VL_JS_FAIL; j->err = why; return why; }
    // defence in depth: every planned request is re-checked
    for (unsigned i = 0; i < j->nsteps; i++) {
        vl_svc_class c = vl_svc_classify(j->step[i].req, j->step[i].rlen);
        if (c == VL_SVC_BLOCKED || (c == VL_SVC_MAINT && !confirm)) { j->st = VL_JS_FAIL; j->err = "policy"; return "policy"; }
    }
    j->st = VL_JS_RUN;
    j->deadline = now;   // first action at the next step()
    return NULL;
}

void vl_job_abort(vl_job *j, const char *why) {
    if (j->st != VL_JS_RUN) return;
    j->st = VL_JS_FAIL; j->err = why; j->waiting = false; j->scanning = false;
}

static void send_scan(vl_job *j, uint64_t now) {
    vl_frame f;
    memset(&f, 0, sizeof f);
    if (j->addressing == VL_ADDR_BMW_EXT) {
        f.id = 0x6F1; f.len = 8;
        const uint8_t d[8] = {0xDF, 0x02, 0x3E, 0x00, 0xFF, 0xFF, 0xFF, 0xFF};   // TesterPresent to all ECUs
        memcpy(f.data, d, 8);
    } else {
        f.id = 0x7DF; f.len = 8;
        const uint8_t d[8] = {0x02, 0x01, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC};   // OBD supported PIDs 01-20
        memcpy(f.data, d, 8);
    }
    if (!j->io.can_tx(j->io.u, j->ch, &f)) { vl_job_abort(j, "tx_refused"); return; }
    j->deadline = now + VL_J_SCAN_MS;
}

static void decode(vl_job *j, const vl_jstep *s, const uint8_t *r, size_t n, char *t, size_t cap) {
    t[0] = 0;
    if (vl_uds_is_neg(r, n)) { snprintf(t, cap, "negative response %02X %s", r[2], vl_nrc_name(r[2])); return; }
    if (n < 1 || r[0] != (uint8_t)(s->req[0] + 0x40)) { snprintf(t, cap, "unexpected response"); return; }
    if ((r[0] == 0x62 && n >= 20 && r[1] == 0xF1 && r[2] == 0x90) || (r[0] == 0x49 && n >= 20 && r[1] == 0x02)) {
        const uint8_t *v = r + n - 17;
        char vin[18];
        for (int i = 0; i < 17; i++) vin[i] = (v[i] >= '0' && v[i] <= 'Z' && (v[i] <= '9' || v[i] >= 'A')) ? (char)v[i] : '?';
        vin[17] = 0;
        if (!j->vin[0]) memcpy(j->vin, vin, 18);
        snprintf(t, cap, "VIN %s", vin);
        return;
    }
    if (r[0] == 0x59 && n >= 3 && r[1] == 0x02) {
        size_t o = (size_t)snprintf(t, cap, "DTC:");
        for (size_t i = 3; i + 4 <= n; i += 4) {
            char d[7];
            vl_dtc_uds(r[i], r[i + 1], r[i + 2], d);
            j->ndtc++;
            int k = snprintf(t + o, cap - o, " %s/%02X", d, r[i + 3]);
            if (k < 0 || (size_t)k >= cap - o) break;
            o += (size_t)k;
        }
        if (n <= 3) snprintf(t + o, cap - o, " none");
        return;
    }
    if ((r[0] == 0x43 || r[0] == 0x47) && n >= 2) {
        size_t o = (size_t)snprintf(t, cap, "%s:", r[0] == 0x43 ? "stored" : "pending");
        unsigned cnt = r[1];
        for (unsigned i = 0; i < cnt && 2 + 2 * i + 1 < n; i++) {
            char d[6];
            vl_dtc_obd(r[2 + 2 * i], r[3 + 2 * i], d);
            j->ndtc++;
            int k = snprintf(t + o, cap - o, " %s", d);
            if (k < 0 || (size_t)k >= cap - o) break;
            o += (size_t)k;
        }
        if (!cnt) snprintf(t + o, cap - o, " none");
        return;
    }
    if (r[0] == 0x41 && n >= 3) {
        unsigned A = r[2], B = n >= 4 ? r[3] : 0;
        switch (r[1]) {
        case 0x0C: snprintf(t, cap, "engine speed %u rpm", (A * 256 + B) / 4); return;
        case 0x05: snprintf(t, cap, "coolant %d C", (int)A - 40); return;
        case 0x0D: snprintf(t, cap, "vehicle speed %u km/h", A); return;
        case 0x42: snprintf(t, cap, "module voltage %u.%03u V", (A * 256 + B) / 1000, (A * 256 + B) % 1000); return;
        case 0x0F: snprintf(t, cap, "intake air %d C", (int)A - 40); return;
        case 0x11: snprintf(t, cap, "throttle %u %%", A * 100 / 255); return;
        default: break;
        }
    }
    if (r[0] == 0x54 || r[0] == 0x44) { snprintf(t, cap, "fault memory cleared"); return; }
    snprintf(t, cap, "positive response");
}

static void next_step(vl_job *j, uint64_t now) {
    if (j->cur >= j->nsteps) {
        j->st = VL_JS_DONE;
        return;
    }
    const vl_jstep *s = &j->step[j->cur];
    vl_tp_cfg c = cfg_for(j, s->ecu);
    vl_tp_init(&j->tp, &c, j->buf, sizeof j->buf);
    if (!vl_tp_send(&j->tp, s->req, s->rlen, now)) { vl_job_abort(j, "tp_send"); return; }
    j->waiting = true;
    j->deadline = now + VL_J_P2_MS;
}

void vl_job_step(vl_job *j, uint64_t now) {
    if (j->st != VL_JS_RUN) return;
    if (j->scanning) {
        if (!j->scan_sent) { j->scan_sent = true; send_scan(j, now); return; }
        if (now < j->deadline) return;
        // scan window over
        j->scanning = false;
        char list[3 * VL_J_STEPS + 1] = "";
        size_t ll = 0;
        for (unsigned i = 0; i < j->nfound && ll + 4 <= sizeof list; i++)
            ll += (size_t)snprintf(list + ll, sizeof list - ll, i ? ",%02X" : "%02X", j->found[i]);
        uint8_t req[1] = {0};
        record(j, 0xDF, req, 0, NULL, 0, j->nfound ? list : "no ECU answered");   // 0xDF = functional
        if (j->kind == VL_J_DTC) {
            static const uint8_t DTC_UDS[] = {0x19, 0x02, 0x0C}, O3[] = {0x03};
            for (unsigned i = 0; i < j->nfound; i++)
                add_step(j, j->found[i], j->addressing == VL_ADDR_BMW_EXT ? DTC_UDS : O3, j->addressing == VL_ADDR_BMW_EXT ? 3 : 1);
        }
        j->deadline = now;
        next_step(j, now);
        return;
    }
    if (!j->waiting) { next_step(j, now); return; }
    vl_frame f;
    while (vl_tp_poll(&j->tp, now, &f))
        if (!j->io.can_tx(j->io.u, j->ch, &f)) { vl_job_abort(j, "tx_refused"); return; }
    const vl_jstep *s = &j->step[j->cur];
    if (j->tp.st == VL_TP_ERR) {
        record(j, s->ecu, s->req, s->rlen, NULL, 0, vl_tp_err_name(j->tp.err));
        j->waiting = false; j->cur++;
        return;
    }
    if (vl_tp_done(&j->tp)) {
        if (vl_uds_pending(j->buf, j->tp.len)) {      // 0x78: keep waiting for the real answer
            vl_tp_reset(&j->tp); j->tp.st = VL_TP_TX_DONE; j->deadline = now + VL_J_P2X_MS;
            return;
        }
        char text[256];
        decode(j, s, j->buf, j->tp.len, text, sizeof text);
        record(j, s->ecu, s->req, s->rlen, j->buf, j->tp.len, text);
        j->waiting = false;
        j->cur++;
        // VIN: stop at the first positive answer
        if (j->kind == VL_J_VIN && j->vin[0]) j->cur = j->nsteps;
        return;
    }
    if (now >= j->deadline && j->tp.st != VL_TP_RX_CF) {
        record(j, s->ecu, s->req, s->rlen, NULL, 0, "no response");
        j->waiting = false; j->cur++;
    }
}

void vl_job_rx(vl_job *j, uint8_t ch, const vl_frame *f, uint64_t now) {
    if (j->st != VL_JS_RUN || ch != j->ch) return;
    if (j->scanning && j->scan_sent) {
        uint8_t ecu;
        if (j->addressing == VL_ADDR_BMW_EXT) {
            if (f->ext || f->id < 0x600 || f->id > 0x6FF || f->id == 0x6F1 || f->len < 1 || f->data[0] != 0xF1) return;
            ecu = (uint8_t)(f->id - 0x600);
        } else {
            if (f->ext || f->id < 0x7E8 || f->id > 0x7EF) return;
            ecu = (uint8_t)(f->id - 0x7E8);
        }
        for (unsigned i = 0; i < j->nfound; i++) if (j->found[i] == ecu) return;
        if (j->nfound < VL_J_STEPS) j->found[j->nfound++] = ecu;
        return;
    }
    if (j->waiting) vl_tp_rx(&j->tp, f, now);
}
