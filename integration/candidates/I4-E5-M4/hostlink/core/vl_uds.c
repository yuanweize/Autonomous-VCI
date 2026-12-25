// See vl_uds.h.
#include "vl_uds.h"
#include <stdio.h>
#include <string.h>

vl_svc_class vl_svc_classify(const uint8_t *r, size_t n) {
    if (!r || n == 0) return VL_SVC_BLOCKED;
    uint8_t sid = r[0];
    switch (sid) {
    // OBD (J1979): read modes; 0x04 clears emission DTCs; 0x08 controls on-board systems.
    case 0x01: case 0x02: case 0x03: case 0x05: case 0x06: case 0x07: case 0x09: case 0x0A: return VL_SVC_READ;
    case 0x04: return VL_SVC_MAINT;
    // UDS
    case 0x10: {                      // DiagnosticSessionControl: default and extended only (no programming 0x02)
        if (n < 2) return VL_SVC_BLOCKED;
        uint8_t s = r[1] & 0x7F;
        return (s == 0x01 || s == 0x03) ? VL_SVC_READ : VL_SVC_BLOCKED;
    }
    case 0x3E: return n >= 2 && (r[1] & 0x7F) == 0x00 ? VL_SVC_READ : VL_SVC_BLOCKED; // TesterPresent
    case 0x19: return VL_SVC_READ;    // ReadDTCInformation (every sub-function only reads)
    case 0x22: return n >= 3 && (n - 1) % 2 == 0 ? VL_SVC_READ : VL_SVC_BLOCKED; // ReadDataByIdentifier
    case 0x24: return VL_SVC_READ;    // ReadScalingDataByIdentifier
    case 0x14: return VL_SVC_MAINT;   // ClearDiagnosticInformation
    default: return VL_SVC_BLOCKED;   // 0x11 reset, 0x23 memory read, 0x27 security, 0x28 comm control, 0x29 auth,
                                      // 0x2E/0x2F/0x31/0x34-0x38/0x3D writes, routines and transfers, 0x85, 0x86, 0x87 ...
    }
}

const char *vl_svc_class_name(vl_svc_class c) {
    return c == VL_SVC_READ ? "read" : c == VL_SVC_MAINT ? "maintenance_confirm" : "blocked";
}

const char *vl_svc_name(uint8_t s) {
    switch (s) {
    case 0x01: return "OBD current data"; case 0x02: return "OBD freeze frame"; case 0x03: return "OBD stored DTCs";
    case 0x04: return "OBD clear DTCs"; case 0x07: return "OBD pending DTCs"; case 0x09: return "OBD vehicle info";
    case 0x0A: return "OBD permanent DTCs"; case 0x10: return "DiagnosticSessionControl"; case 0x11: return "ECUReset";
    case 0x14: return "ClearDiagnosticInformation"; case 0x19: return "ReadDTCInformation"; case 0x22: return "ReadDataByIdentifier";
    case 0x27: return "SecurityAccess"; case 0x28: return "CommunicationControl"; case 0x2E: return "WriteDataByIdentifier";
    case 0x31: return "RoutineControl"; case 0x34: return "RequestDownload"; case 0x3E: return "TesterPresent";
    case 0x85: return "ControlDTCSetting"; default: return "other";
    }
}

const char *vl_nrc_name(uint8_t n) {
    switch (n) {
    case 0x10: return "generalReject"; case 0x11: return "serviceNotSupported"; case 0x12: return "subFunctionNotSupported";
    case 0x13: return "incorrectMessageLengthOrInvalidFormat"; case 0x14: return "responseTooLong"; case 0x21: return "busyRepeatRequest";
    case 0x22: return "conditionsNotCorrect"; case 0x24: return "requestSequenceError"; case 0x31: return "requestOutOfRange";
    case 0x33: return "securityAccessDenied"; case 0x78: return "responsePending"; case 0x7E: return "subFunctionNotSupportedInActiveSession";
    case 0x7F: return "serviceNotSupportedInActiveSession"; default: return "other";
    }
}

void vl_dtc_obd(uint8_t a, uint8_t b, char out[6]) {
    static const char L[] = "PCBU";
    snprintf(out, 6, "%c%X%X%02X", L[a >> 6], (a >> 4) & 3, a & 0x0F, b);
}
void vl_dtc_uds(uint8_t a, uint8_t b, uint8_t c, char out[7]) { snprintf(out, 7, "%02X%02X%02X", a, b, c); }

static int nib(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
int vl_hex_parse(const char *s, uint8_t *out, size_t cap) {
    size_t n = 0;
    int hi = -1;
    for (; s && *s; s++) {
        if (*s == ' ') { if (hi >= 0) return -1; continue; }
        int v = nib(*s);
        if (v < 0) return -1;
        if (hi < 0) hi = v;
        else { if (n >= cap) return -1; out[n++] = (uint8_t)(hi << 4 | v); hi = -1; }
    }
    return hi >= 0 ? -1 : (int)n;
}
void vl_hex_fmt(const uint8_t *b, size_t n, char *out, size_t cap, bool sp) {
    size_t o = 0;
    if (cap) out[0] = 0;
    for (size_t i = 0; i < n; i++) {
        int k = snprintf(out + o, cap - o, sp && i ? " %02X" : "%02X", b[i]);
        if (k < 0 || (size_t)k >= cap - o) return;
        o += (size_t)k;
    }
}
