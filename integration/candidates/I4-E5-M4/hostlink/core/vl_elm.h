// ELM327 v1.5 compatible command interpreter (subset used by common OBD apps), served on TCP 35000 on both host
// links while an "elm327" session runs. Requests are checked with vl_svc_classify(): BLOCKED services answer
// "ERR POLICY"; MAINT (clear DTCs) only when the session was started with allow_maint. Transmit CAN identifiers are
// limited to diagnostic ranges (11-bit 0x600-0x7FF, 29-bit 0x18DA/0x18DB xxxx). Monitor-all (ATMA) is receive-only.
// Protocols: 6/7/8/9 (ISO 15765-4 CAN 11/29-bit, 500/250 kbit/s), 3 (ISO 9141-2), 4/5 (ISO 14230-4 5-baud / fast).
#pragma once
#include "vl_isotp.h"
#include "vl_vio.h"

#define VL_ELM_OUT 4096
#define VL_ELM_RESP 4

typedef struct {
    vl_tp tp;
    uint8_t buf[512];
    bool used;
    uint32_t rx_id;
} vl_elm_rsp;

typedef struct {
    vl_vio io;
    uint8_t ch;
    bool kline_ok, allow_maint;
    // settings (ATD defaults)
    bool echo, lf, spaces, headers, caf, monitor;
    uint8_t proto;           // 0 = auto (CAN 11/500)
    uint32_t hdr;            // 0 = default for the protocol
    int16_t cea;             // CAN extended address byte for TX (-1 off)
    uint8_t ta;              // tester address (ATTA), default 0xF1
    uint32_t cra;            // receive filter (0 = automatic)
    uint8_t cp;              // 29-bit priority byte
    uint16_t timeout_ms;
    // input line
    char line[96];
    size_t ln;
    // output
    char out[VL_ELM_OUT];
    size_t olen;
    // request in progress
    bool busy;
    uint64_t deadline, last_rx;
    uint8_t want, got;
    vl_tp txp;
    uint8_t txbuf[64];
    vl_elm_rsp rsp[VL_ELM_RESP];
    // K-line
    bool k_ready, k_init_pending;
    uint8_t kq[64]; uint8_t kqlen;          // request waiting for init
    uint8_t krx[260]; size_t krxn;
    uint8_t kecho;                          // own bytes still to be discarded (K is a single wire)
    uint64_t k_last;
    uint32_t n_req, n_blocked;
} vl_elm;

void vl_elm_init(vl_elm *e, const vl_vio *io, uint8_t ch, bool kline_ok, bool allow_maint);
void vl_elm_input(vl_elm *e, const char *b, size_t n, uint64_t now);
void vl_elm_step(vl_elm *e, uint64_t now);
void vl_elm_rx(vl_elm *e, uint8_t ch, const vl_frame *f, uint64_t now);
void vl_elm_k_rx(vl_elm *e, const uint8_t *b, size_t n, uint64_t now);
void vl_elm_k_init_done(vl_elm *e, bool ok, uint64_t now);
size_t vl_elm_take(vl_elm *e, char *dst, size_t cap);
