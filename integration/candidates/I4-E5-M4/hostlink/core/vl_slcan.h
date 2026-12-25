// Lawicel SLCAN ASCII protocol (with the common CAN FD extension d/D/b/B), on TCP 3333 while an "slcan" session runs.
// Works with python-can ("slcan", channel "socket://<box>:3333") and other SLCAN tools.
// Receive works on every profile that allows the mode. Transmit is accepted ONLY when the session supervisor grants
// raw_tx (bench fixture profile) and the port was opened with 'O'; otherwise every transmit command returns BEL.
#pragma once
#include "vl_vio.h"

typedef struct {
    vl_vio io;
    uint8_t ch;
    uint32_t session_bps;  // bitrate of the session; 'S' must agree
    bool raw_tx;
    bool open, listen_only, ts;
    uint32_t bps;
    char line[160];
    size_t ln;
    char out[4096];
    size_t olen;
    uint32_t rx, tx, refused, overrun;
} vl_slcan;

void vl_slcan_init(vl_slcan *s, const vl_vio *io, uint8_t ch, uint32_t session_bps, bool raw_tx);
void vl_slcan_input(vl_slcan *s, const char *b, size_t n, uint64_t now);
void vl_slcan_rx(vl_slcan *s, uint8_t ch, const vl_frame *f, uint64_t now);
size_t vl_slcan_take(vl_slcan *s, char *dst, size_t cap);
