// Shared CAN / CAN FD frame type for the portable vehicle-link core (hostlink-0.4.0).
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t id;       // 11-bit or 29-bit identifier
    uint8_t len;       // payload bytes: 0..8 classic, one of 0..8,12,16,20,24,32,48,64 for FD
    bool ext;          // 29-bit identifier
    bool fd;           // CAN FD frame format
    bool brs;          // FD bit-rate switch
    uint8_t data[64];
} vl_frame;

// Smallest valid CAN FD payload length >= n (n <= 64).
static inline uint8_t vl_fd_len(uint8_t n) {
    static const uint8_t L[] = {8, 12, 16, 20, 24, 32, 48, 64};
    if (n <= 8) return n;
    for (unsigned i = 0; i < sizeof L; i++) if (n <= L[i]) return L[i];
    return 64;
}
static inline bool vl_fd_len_valid(uint8_t n) { return n <= 8 || vl_fd_len(n) == n; }
