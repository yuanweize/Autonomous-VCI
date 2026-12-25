// VCI host-link core: one HTTP API for both host links (USB CDC-NCM and Wi-Fi SoftAP).
// Portable C11, no heap, no OS calls. The firmware and the host simulator compile this same file,
// so the offline tests exercise the logic that ships in the image.
//
// This module never touches CAN, K-Line, vehicle Ethernet or any GPIO itself. It serves pairing, box version/link
// status and the SIMULATED dataset SIMDIAG-1; from hostlink-0.4.0 it forwards paired /api/vehicle/* requests to the
// vehicle-link core (vl_vehicle.c), which owns every vehicle-side decision. Firmware upload stays refused.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VL_API_VERSION 2
#define VL_SLOTS 8            // paired clients kept in NVS
#define VL_PIN_LEN 8          // decimal digits printed on the unit label
#define VL_PENDING 4          // outstanding pairing challenges
#define VL_CHALLENGE_MS 60000 // challenge lifetime
#define VL_FREE_FAILS 5       // wrong proofs before lockout starts
#define VL_LOCK_BASE_MS 30000 // first lockout, doubles each further failure
#define VL_LOCK_MAX_MS (15u * 60u * 1000u)
#define VL_BODY_MAX 8192

typedef enum { VL_LINK_USB = 0, VL_LINK_WIFI = 1, VL_LINK_N } vl_link;

typedef struct {
    uint8_t used;
    uint8_t link;          // link the client paired on (informational only; a token works on either link)
    uint8_t hash[32];      // SHA-256 of the bearer token; the token itself is never stored
    char label[32];
    uint32_t serial;       // monotonic pairing counter, used for LRU replacement
} vl_slot;

// Persisted state (NVS on the box, a file on the host simulator). Fixed layout, versioned.
typedef struct {
    uint32_t magic;        // VL_MAGIC
    uint32_t version;      // layout version
    char pin[VL_PIN_LEN + 1];
    uint8_t salt[16];
    uint32_t fails;        // consecutive failed proofs, survives reboot
    uint32_t serial;
    vl_slot slot[VL_SLOTS];
} vl_store;
#define VL_MAGIC 0x56434931u /* "VCI1" */
#define VL_STORE_VERSION 1u

// Live facts the platform reports; the core only formats them.
typedef struct {
    bool usb_vbus;          // VBUS present on J1 (ADC on VBUS_P divider)
    unsigned usb_vbus_mv;   // VBUS_P estimate in mV, 0 if unknown
    bool usb_mounted;       // USB configured by a host (NCM function active)
    bool usb_net_up;        // NCM link up and IP assigned
    bool wifi_ap_up;
    unsigned wifi_clients;
    const char *wifi_ssid;
    unsigned prot_mv;       // vehicle-side protected rail estimate, 0 if absent/unknown
    const char *power_source; // "usb", "vehicle", "both", "unknown"
    unsigned boot_count;
    bool vehicle_isolated;  // INHIBIT, K_BLOCK, STB high, PHY_RESET_N and ACT_EN low, read back
    // r15 (core/vl_policy.h): supply policy and DLC pin 8 activation interlock, reported as evaluated
    const char *power_policy; // reason string from vl_power_policy
    int wifi_max_dbm;
    bool softap_allowed;
    int pin8_mv;            // DLC pin 8 readback (ACT_ADC x 11)
    const char *act_state;  // vl_act_state_name
    const char *act_fault;  // vl_act_fault_name
} vl_live;

typedef struct {
    uint64_t (*now_ms)(void *ctx);                    // monotonic since boot
    void (*random)(void *ctx, uint8_t *out, size_t n); // CSPRNG (esp_fill_random / getentropy)
    bool (*save)(void *ctx, const vl_store *s);        // persist; return false on failure
    void (*live)(void *ctx, vl_live *out);
    void *ctx;
    const char *device_id;   // e.g. "VCI-1A2B3C" from the base MAC
    const char *fw_version;  // e.g. "hostlink-0.1.0"
    const char *build_id;    // git/dirty fingerprint of the sources
    const char *pcb_sha;     // board this image targets
    const char *const *hosts; // allowed Host header values (NULL-terminated); DNS-rebinding guard
} vl_platform;

typedef struct {
    uint8_t nonce[16];
    uint64_t expires;
    bool used;
} vl_pending;

typedef struct {
    vl_platform p;
    vl_store st;
    vl_pending pend[VL_PENDING];
    uint64_t lock_until;
    uint32_t requests[VL_LINK_N];
    void *veh;           // vl_veh * (hostlink-0.4.0), NULL = no vehicle link in this build (all /api/vehicle refused)
} vl_ctx;

typedef struct {
    const char *method;  // "GET", "POST"
    const char *path;    // without query string
    const char *host;    // Host header or NULL
    const char *auth;    // Authorization header or NULL
    const char *body;    // may be NULL
    size_t body_len;
    vl_link link;        // which host link the request arrived on
} vl_req;

typedef struct {
    int status;
    const char *type;    // content type
    char body[VL_BODY_MAX];
    size_t len;
} vl_resp;

// Initialise from a loaded store. If `loaded` is NULL or invalid, a new PIN and salt are generated
// and saved (bench bring-up). Returns true if a new identity was created.
bool vl_init(vl_ctx *c, const vl_platform *p, const vl_store *loaded);
// Handle one request. Never blocks. Returns resp->status.
int vl_handle(vl_ctx *c, const vl_req *rq, vl_resp *rs);
// Revoke every paired client (debug console / factory reset path only).
void vl_revoke_all(vl_ctx *c);
// Derived pairing key K = HMAC-SHA256(key = PIN ascii, msg = salt). Exposed for tests.
void vl_pair_key(const vl_store *s, uint8_t k[32]);
const char *vl_link_name(vl_link l);
// Host-header guard for non-API paths (the UI page) served by the platform.
bool vl_host_allowed(const vl_ctx *c, const char *host);
