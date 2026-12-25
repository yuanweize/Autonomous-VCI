// Built-in diagnostic jobs over CAN (ISO 15765-2 transport + UDS / OBD-II). Read-only by construction:
// every request is checked with vl_svc_classify(); MAINT (clear fault memory) needs the job's confirm flag, BLOCKED never
// leaves the box. One job at a time; results are kept as JSON for GET /api/vehicle/job.
#pragma once
#include "vl_isotp.h"
#include "vl_profile.h"
#include "vl_vio.h"

typedef enum { VL_J_NONE = 0, VL_J_VIN, VL_J_SCAN, VL_J_DTC, VL_J_CLEAR, VL_J_OBD_LIVE, VL_J_OBD_DTC, VL_J_OBD_CLEAR, VL_J_READ, VL_J_N } vl_jkind;
typedef enum { VL_JS_IDLE = 0, VL_JS_RUN, VL_JS_DONE, VL_JS_FAIL } vl_jstate;

#define VL_J_STEPS 24
#define VL_J_OUT 3072
#define VL_J_P2_MS 1000      // response timeout
#define VL_J_P2X_MS 5000     // after 0x78 response pending
#define VL_J_SCAN_MS 1000    // collection window for the functional ECU scan

typedef struct { uint8_t ecu; uint8_t req[16]; uint8_t rlen; } vl_jstep;

typedef struct {
    vl_vio io;
    uint8_t ch;
    vl_addr addressing;
    vl_jkind kind;
    vl_jstate st;
    uint32_t id;               // job number
    const char *err;
    vl_jstep step[VL_J_STEPS];
    uint8_t nsteps, cur;
    vl_tp tp;
    uint8_t buf[VL_TP_MAX];
    uint64_t deadline;
    bool waiting;
    // scan
    uint8_t found[VL_J_STEPS];
    uint8_t nfound;
    bool scanning, scan_sent;
    // output JSON (results array) and parsed facts
    char out[VL_J_OUT];
    size_t olen;
    char vin[18];
    unsigned ndtc;
} vl_job;

void vl_job_init(vl_job *j, const vl_vio *io);
// Start a job. `ecu` (-1 = default for the kind), `arg` = DID (VL_J_READ: hex request) . Returns NULL or refusal reason.
const char *vl_job_start(vl_job *j, vl_jkind k, uint8_t ch, vl_addr a, int ecu, const char *arg, bool confirm, uint64_t now);
void vl_job_step(vl_job *j, uint64_t now);
void vl_job_rx(vl_job *j, uint8_t ch, const vl_frame *f, uint64_t now);
void vl_job_abort(vl_job *j, const char *why);
const char *vl_job_kind_name(vl_jkind k);
vl_jkind vl_job_kind_parse(const char *s);
const char *vl_job_state_name(vl_jstate s);
