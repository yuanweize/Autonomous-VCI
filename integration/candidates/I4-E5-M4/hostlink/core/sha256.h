// Portable SHA-256 / HMAC-SHA256 (FIPS 180-4, RFC 2104). Same code on ESP32-S31 and host.
#pragma once
#include <stddef.h>
#include <stdint.h>
typedef struct { uint32_t h[8]; uint64_t n; uint8_t buf[64]; size_t used; } vl_sha256_ctx;
void vl_sha256_init(vl_sha256_ctx *s);
void vl_sha256_update(vl_sha256_ctx *s, const void *data, size_t len);
void vl_sha256_final(vl_sha256_ctx *s, uint8_t out[32]);
void vl_sha256(const void *data, size_t len, uint8_t out[32]);
void vl_hmac_sha256(const void *key, size_t klen, const void *msg, size_t mlen, uint8_t out[32]);
