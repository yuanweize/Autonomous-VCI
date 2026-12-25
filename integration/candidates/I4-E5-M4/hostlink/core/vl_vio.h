// Services the vehicle core (vl_vehicle.c) offers to its protocol engines (built-in jobs, ELM327 port, SLCAN port).
// Every transmit goes through vl_vehicle, which refuses it unless the session supervisor allows TX on that channel.
#pragma once
#include "vl_can.h"

typedef struct {
    bool (*can_tx)(void *u, uint8_t ch, const vl_frame *f);
    bool (*k_tx)(void *u, const uint8_t *b, size_t n);
    bool (*k_init)(void *u, uint8_t kind, uint8_t addr);  // kind 1 = ISO 14230 fast init, 2 = 5-baud (ISO 9141-2 / 14230)
    int32_t (*battery_mv)(void *u);
    void *u;
} vl_vio;
