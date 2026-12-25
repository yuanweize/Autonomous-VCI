// Deterministic arrivals. One drain per millisecond, no retries. Not an MCU timing model.
#include "capture.h"
#include <stdio.h>
#include <assert.h>
static void run(unsigned per_ms,unsigned bytes,unsigned gap_ms){
    Capture c={0};
    reset_stopped(&c);
    atomic_store(&c.active,true);
    unsigned delivered[2]={0},miss[2]={0},next[2]={0},peak[2]={0};
    uint8_t out[WIRE_MAX];
    for(unsigned t=0;t<1000;t++){
        for(unsigned j=0;j<per_ms;j++)for(unsigned i=0;i<2;i++){
            Frame f={.channel=i,.len=bytes,.us=t*1000+j*1000/per_ms,.id=0x70+i,.flags=FD|BRS};
            bool ok=publish(&c,&f);
            unsigned depth=atomic_load(&c.bus[i].wr)-atomic_load(&c.bus[i].rd);
            assert(depth<=CAP && (ok||depth==CAP));
            if(depth>peak[i])peak[i]=depth;
        }
        // gap_ms is the interval BETWEEN successful drains, including the recovery tick.
        if(t>=100 && t<99+gap_ms)continue;
        for(unsigned i=0;i<2;i++){
            Frame f;
            while(consume(&c,i,&f)){
                assert(f.channel==i && f.seq>=next[i] && f.id==0x70+i);
                miss[i]+=f.seq-next[i];next[i]=f.seq+1;
                assert(encode(&f,out,sizeof out)==22+bytes);
                delivered[i]++;
            }
        }
    }
    unsigned theoretical=per_ms*gap_ms>CAP?per_ms*gap_ms-CAP:0;
    for(unsigned i=0;i<2;i++){
        assert(atomic_load(&c.bus[i].drops)==theoretical && miss[i]==theoretical);
        assert(next[i]==1000*per_ms && delivered[i]+miss[i]==next[i]);
        assert(atomic_load(&c.bus[i].peak)==peak[i]);
        assert(peak[i]==(theoretical?CAP:per_ms*gap_ms));
        printf("%u,%u,%u,%u,%u,%u,%u,%u\n",i,1000*per_ms,bytes,gap_ms,peak[i],delivered[i],miss[i],per_ms*2000*(22+bytes));
    }
}
int main(void){
    puts("channel,offered_frames_per_s,payload_B,drain_interval_once_ms,peak_slots,delivered,dropped,both_channels_offered_Bps");
    for(unsigned i=1;i<=40;i++){run(2,64,i);run(8,0,i);}
}
