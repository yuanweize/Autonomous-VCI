// Diagnostic request policy and helpers (SAE J1979 / ISO 15031-5 OBD modes and ISO 14229-1 UDS services).
//
// This box's OWN diagnostic paths (built-in jobs, ELM327-compatible port) only ever send requests of class READ, or
// MAINT after an explicit user confirmation. Everything that changes ECU state beyond clearing fault memory is BLOCKED
// here, including security access, writes, routines, downloads, resets, communication control and programming sessions.
// ECU programming/coding is only possible through the transparent vehicle-Ethernet bridge used by an authorised
// OEM tool (ISTA/E-Sys etc.), which performs its own authentication; this box neither implements nor bypasses it.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum { VL_SVC_READ = 0, VL_SVC_MAINT, VL_SVC_BLOCKED } vl_svc_class;
vl_svc_class vl_svc_classify(const uint8_t *req, size_t len);
const char *vl_svc_class_name(vl_svc_class c);
const char *vl_svc_name(uint8_t sid);

// Negative response helpers (0x7F sid nrc).
static inline bool vl_uds_is_neg(const uint8_t *r, size_t n) { return n >= 3 && r[0] == 0x7F; }
static inline bool vl_uds_pending(const uint8_t *r, size_t n) { return n >= 3 && r[0] == 0x7F && r[2] == 0x78; }
const char *vl_nrc_name(uint8_t nrc);

// DTC text: OBD 2-byte "P0123"; UDS 3-byte "801C20" (manufacturer numbering, shown as hex).
void vl_dtc_obd(uint8_t a, uint8_t b, char out[6]);
void vl_dtc_uds(uint8_t a, uint8_t b, uint8_t c, char out[7]);

// Hex helpers ("22F190" or "22 F1 90"). Return length or -1.
int vl_hex_parse(const char *s, uint8_t *out, size_t cap);
void vl_hex_fmt(const uint8_t *b, size_t n, char *out, size_t cap, bool spaces);
