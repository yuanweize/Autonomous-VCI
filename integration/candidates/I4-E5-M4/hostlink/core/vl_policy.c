// See vl_policy.h. Pure logic, compiled into the firmware and into the host unit tests.
#include "vl_policy.h"

vl_pwr_out vl_power_policy(vl_pwr_in in) {
    vl_pwr_out o = {true, VL_WIFI_DBM_VEHICLE_ONLY, "no USB: vehicle supply only"};
    if (in.usb_present) { o.wifi_max_dbm = VL_WIFI_DBM_USB; o.reason = "USB present: Wi-Fi TX capped"; }
    if (in.usb_present && in.phy_active) { o.wifi_max_dbm = VL_WIFI_DBM_USB_PHY; o.reason = "USB present with vehicle Ethernet active: Wi-Fi TX capped at 10 dBm"; }
    if (in.usb_configured) { o.softap_allowed = false; o.reason = "USB link configured: SoftAP off (supply budget)"; }
    return o;
}

static bool refuse(vl_act *a, vl_act_fault f) {
    a->st = VL_ACT_OFF; a->fault = f; a->t_ms = 0; a->low = 0; a->risen = false;
    return false;
}
static bool latch(vl_act *a, vl_act_fault f) {
    a->st = VL_ACT_FAULT; a->fault = f; a->t_ms = 0; a->low = 0; a->risen = false;
    return false;
}

bool vl_act_step(vl_act *a, const vl_act_in *in) {
    if (a->st == VL_ACT_FAULT) {
        if (in->clear_fault && !in->request) { a->st = VL_ACT_OFF; a->fault = VL_ACTF_NONE; a->t_ms = 0; }
        return false;
    }
    if (!in->request) { a->st = VL_ACT_OFF; a->t_ms = 0; a->low = 0; a->risen = false; if (in->clear_fault) a->fault = VL_ACTF_NONE; return false; }
    if (!in->profile_allows) return refuse(a, VL_ACTF_PROFILE);
    if (in->prot_mv > VL_ACT_PROT_MAX_MV) return a->st == VL_ACT_ON ? latch(a, VL_ACTF_OVERVOLT) : refuse(a, VL_ACTF_PROT_HIGH);
    if (in->prot_mv < VL_ACT_PROT_MIN_MV) return refuse(a, VL_ACTF_PROT_LOW);   // battery sag: off, not latched
    switch (a->st) {
    case VL_ACT_OFF:
    case VL_ACT_ARMING:
        if (in->pin8_mv > VL_ACT_IDLE_MAX_MV) return refuse(a, VL_ACTF_IDLE_HIGH);
        if (in->pin8_mv < VL_ACT_IDLE_MIN_MV) return refuse(a, VL_ACTF_IDLE_NEG);
        if (a->st == VL_ACT_OFF) { a->st = VL_ACT_ARMING; a->t_ms = 0; a->fault = VL_ACTF_NONE; return false; }
        a->t_ms += in->dt_ms;
        if (a->t_ms < VL_ACT_IDLE_SETTLE_MS) return false;
        a->st = VL_ACT_ON; a->t_ms = 0; a->low = 0; a->risen = false;
        return true;
    case VL_ACT_ON:
        a->t_ms += in->dt_ms;
        if (in->pin8_mv > in->prot_mv + VL_ACT_BACKDRIVE_MV) return latch(a, VL_ACTF_BACKDRIVE);
        if (!a->risen) {
            if (in->pin8_mv >= VL_ACT_ON_MIN_MV) { a->risen = true; return true; }
            if (a->t_ms >= VL_ACT_RISE_MS) return latch(a, VL_ACTF_NO_RISE);
            return true;
        }
        if (in->pin8_mv < VL_ACT_SHORT_MV) { if (++a->low >= VL_ACT_SHORT_SAMPLES) return latch(a, VL_ACTF_SHORT); }
        else a->low = 0;
        return true;
    default:
        return latch(a, VL_ACTF_NONE);
    }
}

const char *vl_act_state_name(vl_act_state s) {
    static const char *const n[] = {"off", "arming", "on", "fault"};
    return (unsigned)s < 4 ? n[s] : "invalid";
}
const char *vl_act_fault_name(vl_act_fault f) {
    static const char *const n[] = {"none", "no_profile", "battery_low", "battery_high", "pin8_driven",
                                    "pin8_negative", "no_rise", "short", "backdrive", "overvoltage"};
    return (unsigned)f < 10 ? n[f] : "invalid";
}
