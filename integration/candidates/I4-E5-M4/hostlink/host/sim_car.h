// SIMULATED vehicle for offline tests (hostlink-0.4.0). Not a model of any real vehicle's ECU software: it implements
// only the public ISO 15765-2 / ISO 14229 / SAE J1979 / ISO 14230 behaviour needed to exercise the box's code paths.
//   kind SIM_BMW : D-CAN ECUs 0x10, 0x12, 0x40, 0x60 with BMW extended addressing (0x6F1 + ECU byte / 0x600+ECU + 0xF1)
//   kind SIM_OBD : OBD-II engine ECU 0x7E0/0x7E8 and transmission 0x7E1/0x7E9, functional 0x7DF; K-line ECU (ISO 14230)
// All identifiers (VIN "SIMVCI0F11BENCH01" etc.) are synthetic.
#pragma once
#include "../core/vl_isotp.h"

typedef enum { SIM_BMW = 0, SIM_OBD } sim_kind;
#define SIM_ECUS 4
#define SIM_Q 256

typedef struct {
    uint8_t addr;
    vl_tp tp;
    uint8_t buf[512];
    uint8_t dtc[4][4];
    unsigned ndtc;
    bool pend_once;      // answer the next 0x19 with 0x78 first
    uint64_t due;        // delayed answer time (after 0x78)
    bool has_due;
    uint8_t preq[16];    // request waiting for its delayed answer
    size_t pn;
} sim_ecu;

typedef struct {
    sim_kind kind;
    sim_ecu e[SIM_ECUS];
    unsigned n;
    vl_frame q[SIM_Q];   // frames the car puts on the bus, read by the test
    unsigned qh, qt;
    bool mute;           // car does not answer (timeouts)
    uint32_t seen;       // frames received from the tester
    // K-line
    bool k_awake;
    uint8_t kout[256];
    size_t kn;
} sim_car;

void sim_init(sim_car *c, sim_kind k);
void sim_rx(sim_car *c, const vl_frame *f, uint64_t now);  // tester -> car
void sim_step(sim_car *c, uint64_t now);
bool sim_pop(sim_car *c, vl_frame *f);                       // car -> tester
bool sim_k_init(sim_car *c);
void sim_k_rx(sim_car *c, const uint8_t *b, size_t n);       // tester -> car (K)
size_t sim_k_take(sim_car *c, uint8_t *b, size_t cap);       // car -> tester (K, includes the echo of the tester bytes)
extern const char SIM_VIN[18];
