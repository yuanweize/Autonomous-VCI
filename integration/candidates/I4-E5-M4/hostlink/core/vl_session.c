// See vl_session.h.
#include "vl_session.h"
#include <string.h>

vl_hw vl_hw_safe(void) {
    vl_hw h;
    memset(&h, 0, sizeof h);
    h.inhibit = true; h.k_block = true; h.stb_a = true; h.stb_b = true; h.phy_reset_n = false;
    h.act_request = false; h.wd_kick = false; h.bridge = false; h.bridge_port = VL_BP_USB;
    return h;
}

const char *vl_mode_name(uint8_t m) {
    switch (m) {
    case VL_M_LISTEN: return "listen"; case VL_M_DIAG: return "diag"; case VL_M_ELM: return "elm327";
    case VL_M_SLCAN: return "slcan"; case VL_M_ENET: return "enet"; default: return "none";
    }
}
uint8_t vl_mode_parse(const char *s) {
    if (!s) return 0;
    static const uint8_t M[] = {VL_M_LISTEN, VL_M_DIAG, VL_M_ELM, VL_M_SLCAN, VL_M_ENET};
    for (unsigned i = 0; i < sizeof M; i++) if (!strcmp(s, vl_mode_name(M[i]))) return M[i];
    return 0;
}

static bool one_bit(uint8_t m) { return m && !(m & (m - 1)); }
static bool tx_mode(const vl_sess_req *r, const vl_profile *p) {
    return r->mode == VL_M_DIAG || r->mode == VL_M_ELM || (r->mode == VL_M_SLCAN && p->raw_tx);
}

const char *vl_sess_start(vl_sess *s, const vl_sess_req *r, const vl_sess_in *in) {
    if (s->active) return "session_active";
    if (!one_bit(r->mode)) return "bad_mode";
    if (in->pf == VL_PF_NONE) return "no_adapter";
    const vl_profile *p = vl_profile_get(in->pf);
    if (!(p->modes & r->mode)) return "mode_not_in_profile";
    if (!p->vehicle && !in->bench_unlocked) return "bench_console_unlock_required";
    if (p->vehicle) {
        uint8_t need = (r->mode == VL_M_LISTEN || r->mode == VL_M_SLCAN) ? VL_ACC_BENCH : VL_ACC_TRANSPORT;
        if (in->accept < need) return need == VL_ACC_BENCH ? "unit_not_bench_accepted" : "unit_not_transport_validated";
    }
    if (!in->pwr_car) return "no_vehicle_supply";
    if (in->prot_mv < VL_S_START_MIN_MV || in->prot_mv > VL_S_MAX_MV) return "battery_out_of_range";
    if (r->mode == VL_M_ENET) {
        if (!p->eth) return "no_ethernet_in_profile";
        if (in->prot_mv < VL_S_ENET_MIN_MV) return "battery_low_for_enet";
        if (r->port == VL_BP_USB && !in->usb_mounted) return "usb_link_not_up";
        if (r->port == VL_BP_WIFI && !in->wifi_clients) return "no_wifi_client";
        if (r->port != VL_BP_USB && r->port != VL_BP_WIFI) return "bad_port";
    } else if (r->mode != VL_M_LISTEN) {
        if (r->can_ch > 1 || (r->can_ch == 0 && !p->can_a) || (r->can_ch == 1 && !p->can_b)) return "channel_not_in_profile";
    }
    bool needs_confirm = r->mode == VL_M_ENET || r->mode == VL_M_ELM || (r->mode == VL_M_SLCAN && p->raw_tx);
    if (needs_confirm && !r->confirm) return "confirmation_required";
    s->active = true; s->req = *r; s->pf = in->pf; s->started = in->now; s->last_alive = in->now;
    s->low_since = 0; s->nopwr_since = 0; s->stop_reason = NULL; s->starts++;
    return NULL;
}

void vl_sess_stop(vl_sess *s, const char *why) {
    if (!s->active) return;
    s->active = false; s->stop_reason = why; s->stops++;
}

vl_hw vl_sess_step(vl_sess *s, const vl_sess_in *in) {
    vl_hw h = vl_hw_safe();
    if (!s->active) return h;
    const vl_profile *p = vl_profile_get(s->pf);
    // conditions checked every step, in order of severity
    if (in->pf != s->pf) { vl_sess_stop(s, "adapter_changed"); return h; }
    if (p->vehicle) {   // acceptance can be lowered from the console at any time (e.g. a failed re-test)
        uint8_t need = (s->req.mode == VL_M_LISTEN || s->req.mode == VL_M_SLCAN) ? VL_ACC_BENCH : VL_ACC_TRANSPORT;
        if (in->accept < need) { vl_sess_stop(s, "acceptance_revoked"); return h; }
    } else if (!in->bench_unlocked) { vl_sess_stop(s, "bench_lock"); return h; }
    if (in->prot_mv > VL_S_STOP_HIGH_MV) { vl_sess_stop(s, "overvoltage"); return h; }
    if (in->prot_mv < VL_S_STOP_LOW_MV) {
        if (!s->low_since) s->low_since = in->now ? in->now : 1;
        if (in->now - s->low_since >= VL_S_DEBOUNCE_MS) { vl_sess_stop(s, "battery_low"); return h; }
    } else s->low_since = 0;
    if (!in->pwr_car) {
        if (!s->nopwr_since) s->nopwr_since = in->now ? in->now : 1;
        if (in->now - s->nopwr_since >= VL_S_DEBOUNCE_MS) { vl_sess_stop(s, "vehicle_supply_lost"); return h; }
    } else s->nopwr_since = 0;
    if (in->client_alive) s->last_alive = in->now;
    else if (in->now - s->last_alive >= VL_S_LEASE_MS) {
        vl_sess_stop(s, s->req.mode == VL_M_ENET ? "host_link_down" : "client_gone");
        return h;
    }
    bool tx = tx_mode(&s->req, p);
    if (tx && in->bus_off) { vl_sess_stop(s, "can_bus_off"); return h; }
    if (s->req.mode == VL_M_ENET && p->act8 && in->act == VL_ACT_FAULT) { vl_sess_stop(s, "activation_fault"); return h; }

    uint32_t bps = s->req.can_bps ? s->req.can_bps : p->can_a_bps;
    switch (s->req.mode) {
    case VL_M_LISTEN:
        h.stb_a = !p->can_a; h.can_a = p->can_a ? 1 : 0; h.can_a_bps = p->can_a_bps;
        h.stb_b = !p->can_b; h.can_b = p->can_b ? 1 : 0; h.can_b_bps = 500000;
        break;
    case VL_M_DIAG:
    case VL_M_ELM:
    case VL_M_SLCAN:
        if (s->req.can_ch == 0) { h.stb_a = false; h.can_a = tx ? 2 : 1; h.can_a_bps = bps; }
        else { h.stb_b = false; h.can_b = tx ? 2 : 1; h.can_b_bps = bps; }
        if (tx) { h.inhibit = false; h.wd_kick = true; h.tx_allowed = true; }
        h.raw_tx = s->req.mode == VL_M_SLCAN && p->raw_tx;
        if (tx && p->kline && s->req.mode != VL_M_SLCAN) { h.k_block = false; h.kline = true; }
        break;
    case VL_M_ENET:
        h.phy_reset_n = true; h.bridge = true; h.bridge_port = s->req.port; h.act_request = p->act8;
        if (p->can_a) { h.stb_a = false; h.can_a = 1; h.can_a_bps = p->can_a_bps; }  // passive CAN view alongside
        break;
    default:
        vl_sess_stop(s, "bad_mode");
        return vl_hw_safe();
    }
    return h;
}

const char *vl_sleep_step(vl_sleep *s, const vl_sleep_in *in) {
    if (in->session || in->usb_present || !in->pwr_car) { s->low_since = 0; return NULL; }
    if (in->prot_mv >= VL_SLEEP_CHARGING_MV) { s->low_since = 0; return NULL; }
    if (in->prot_mv > 0 && in->prot_mv < VL_SLEEP_BATT_MV) {
        if (!s->low_since) s->low_since = in->now ? in->now : 1;
        if (in->now - s->low_since >= VL_SLEEP_BATT_MS && (!in->wifi_clients)) return "battery_protect";
    } else s->low_since = 0;
    if (in->wifi_clients) return NULL;
    uint64_t last = in->last_can_rx > in->last_client ? in->last_can_rx : in->last_client;
    if (in->now - last >= in->idle_ms) return "vehicle_idle";
    return NULL;
}
