#pragma once
#include <stdatomic.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
enum { EXT=1, FD=2, BRS=4, CAP=64, WIRE_MAX=86 };
typedef struct { uint64_t us; uint32_t id,seq; uint8_t channel,flags,len,data[64]; } Frame;
typedef struct { atomic_uint wr,rd,drops,peak; uint32_t serial; Frame slot[CAP]; } Ring;
typedef struct { Ring bus[2]; atomic_bool active; } Capture;
bool publish(Capture*,const Frame*);
bool consume(Capture*,unsigned,Frame*);
size_t encode(const Frame*,uint8_t*,size_t);
void reset_stopped(Capture*);
