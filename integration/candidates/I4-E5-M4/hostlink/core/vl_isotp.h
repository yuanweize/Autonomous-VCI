// ISO 15765-2 transport (one connection, client or responder), classic CAN and CAN FD.
// Normal addressing (11/29-bit) and extended addressing (one address byte in front of the PCI, as BMW D-CAN uses:
// tester 0x6F1 + ECU address byte, ECU replies on 0x600+ECU with 0xF1 in front).
// Pure logic: the caller feeds received frames and the clock and transmits the frames vl_isotp_poll returns.
// The payload buffer is supplied by the caller and shared by both directions (half duplex request/response).
#pragma once
#include "vl_can.h"

#define VL_TP_MAX 4095u   // largest message without the FD escape length (enough for UDS DTC lists)

typedef struct {
    uint32_t tx_id, rx_id;
    bool ext29;            // identifiers are 29-bit
    int16_t tx_ea, rx_ea;  // extended address byte sent / expected, -1 = normal addressing
    bool fd;               // send CAN FD frames (receive accepts both)
    uint8_t fd_len;        // FD frame length used for FF/CF (8..64, valid FD length)
    uint8_t pad;           // padding byte for unused data bytes (frames are always padded to full length)
    uint8_t bs, stmin_ms;  // flow control we send when receiving
    uint16_t n_bs_ms;      // wait for FC after FF/last CF of a block
    uint16_t n_cr_ms;      // wait for next CF
    uint8_t max_wait;      // FC.WAIT frames tolerated
} vl_tp_cfg;

typedef enum {
    VL_TP_IDLE = 0, VL_TP_TX_SF, VL_TP_TX_FF, VL_TP_WAIT_FC, VL_TP_TX_CF, VL_TP_TX_DONE, VL_TP_RX_CF, VL_TP_RX_DONE, VL_TP_ERR
} vl_tp_state;
typedef enum {
    VL_TPE_NONE = 0, VL_TPE_TOO_LONG, VL_TPE_TIMEOUT_BS, VL_TPE_TIMEOUT_CR, VL_TPE_BAD_SN, VL_TPE_OVERFLOW,
    VL_TPE_WFT_OVRN, VL_TPE_BAD_FRAME, VL_TPE_RX_TOO_LONG, VL_TPE_BUSY
} vl_tp_err;

typedef struct {
    vl_tp_cfg c;
    uint8_t *buf;
    size_t cap;
    vl_tp_state st;
    vl_tp_err err;
    size_t len, off;       // message length / bytes done
    uint8_t sn;
    uint8_t bs_left;       // CFs left in the current block (0 = unlimited)
    uint8_t peer_bs, peer_stmin;
    uint8_t waits;
    bool fc_pending;       // receiving: an FC must go out
    uint64_t t;            // timer reference for N_Bs / N_Cr
    uint64_t next_cf;      // earliest time for the next CF (STmin)
} vl_tp;

void vl_tp_init(vl_tp *t, const vl_tp_cfg *c, uint8_t *buf, size_t cap);
void vl_tp_reset(vl_tp *t);                     // back to IDLE, keep configuration
// Start sending a message. Fails (returns false) if busy or too long.
bool vl_tp_send(vl_tp *t, const uint8_t *msg, size_t len, uint64_t now);
// Next frame to transmit at time `now`, if any. Also runs the timeouts.
bool vl_tp_poll(vl_tp *t, uint64_t now, vl_frame *out);
// Feed one received frame. Returns true if the frame belonged to this connection.
bool vl_tp_rx(vl_tp *t, const vl_frame *f, uint64_t now);
// A complete message has been received (st == VL_TP_RX_DONE); data in buf[0..len).
static inline bool vl_tp_done(const vl_tp *t) { return t->st == VL_TP_RX_DONE; }
const char *vl_tp_err_name(vl_tp_err e);
// Default configuration helpers.
vl_tp_cfg vl_tp_cfg_normal(uint32_t tx, uint32_t rx, bool ext29);
vl_tp_cfg vl_tp_cfg_bmw(uint8_t ecu);           // D-CAN: 0x6F1/ecu -> 0x600+ecu/0xF1
