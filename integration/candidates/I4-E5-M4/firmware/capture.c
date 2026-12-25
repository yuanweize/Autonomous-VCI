#include "capture.h"
_Static_assert(ATOMIC_INT_LOCK_FREE==2 && ATOMIC_BOOL_LOCK_FREE==2,"ISR atomics required");
static bool valid(const Frame *f){
    if(!f || f->channel>1 || f->flags>7 || f->id>((f->flags&EXT)?0x1fffffffu:0x7ffu))return false;
    unsigned n=f->len;
    if(!(f->flags&FD))return !(f->flags&BRS) && n<=8;
    return n<=8 || n==12 || n==16 || n==20 || n==24 || n==32 || n==48 || n==64;
}
// Caller must quiesce BOTH producers and consumers first. Remains disarmed.
void reset_stopped(Capture *c){
    atomic_store(&c->active,false);
    for(unsigned i=0;i<2;i++){
        Ring *q=&c->bus[i];atomic_store(&q->wr,0);atomic_store(&q->rd,0);
        atomic_store(&q->drops,0);atomic_store(&q->peak,0);q->serial=0;
    }
}
// Exactly one producer per physical bus. Never wait for a slow client.
bool publish(Capture *c,const Frame *f){
    if(!c || !valid(f) || !atomic_load(&c->active))return false;
    Ring *q=&c->bus[f->channel];
    unsigned w=atomic_load(&q->wr),seq=q->serial++;
    // One writer. A concurrent reader may free a slot before commit, so this
    // measures the producer's conservative reservation, not exact occupancy.
    unsigned used=w-atomic_load(&q->rd);
    if(used>=CAP){atomic_fetch_add(&q->drops,1);return false;}
    if(used+1>atomic_load_explicit(&q->peak,memory_order_relaxed))
        atomic_store_explicit(&q->peak,used+1,memory_order_relaxed);
    Frame *p=&q->slot[w%CAP];*p=*f;p->seq=seq;
    atomic_store(&q->wr,w+1);return true;
}
bool consume(Capture *c,unsigned bus,Frame *out){
    if(!c || !out || bus>1 || !atomic_load(&c->active))return false;
    Ring *q=&c->bus[bus];unsigned r=atomic_load(&q->rd);
    if(r==atomic_load(&q->wr))return false;
    *out=q->slot[r%CAP];atomic_store(&q->rd,r+1);return true;
}
static void put(uint8_t *p,uint64_t v,unsigned n){for(unsigned i=0;i<n;i++)p[i]=(uint8_t)(v>>(8*i));}
// Version 1 record over a message-oriented transport. CRC16 CCITT-FALSE.
size_t encode(const Frame *f,uint8_t *p,size_t cap){
    if(!valid(f)||!p||cap<22u+f->len)return 0;
    p[0]=1;p[1]=f->channel;p[2]=f->flags;p[3]=f->len;
    put(p+4,f->id,4);put(p+8,f->seq,4);put(p+12,f->us,8);
    for(unsigned i=0;i<f->len;i++)p[20+i]=f->data[i];
    unsigned crc=65535;
    for(unsigned i=0;i<20u+f->len;i++){
        crc^=(unsigned)p[i]<<8;
        for(int j=0;j<8;j++)crc=((crc<<1)^((crc&32768)?0x1021:0))&65535;
    }
    put(p+20+f->len,crc,2);return 22u+f->len;
}
