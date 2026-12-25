#include "capture.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <limits.h>
static Capture c;
static void *producer(void *arg){
    Frame f={.channel=*(unsigned*)arg,.flags=FD|BRS,.len=64};
    for(unsigned i=0;i<100000;i++){
        f.us=i;f.data[63]=(uint8_t)i;
        while(!publish(&c,&f)){}
    }
    return NULL;
}
int main(void){
    Frame a={.channel=0,.id=0x456,.us=0x100000001ull,.len=64,.flags=FD|BRS},b;
    assert(!publish(&c,&a));atomic_store(&c.active,true);
    for(int n=0;n<256;n++){
        a.len=n;bool ok=publish(&c,&a);
        assert(ok==(n<=8||n==12||n==16||n==20||n==24||n==32||n==48||n==64));
        if(ok)assert(consume(&c,0,&b));
    }
    a.len=64;a.flags=BRS;assert(!publish(&c,&a));a.flags=FD;a.id=2048;assert(!publish(&c,&a));
    a.id=0x456;a.flags=FD|BRS;
    atomic_store(&c.bus[0].wr,UINT_MAX-2);atomic_store(&c.bus[0].rd,UINT_MAX-2);
    for(int i=0;i<CAP;i++)assert(publish(&c,&a));
    assert(!publish(&c,&a)&&atomic_load(&c.bus[0].drops)==1);
    assert(atomic_load(&c.bus[0].peak)==CAP && !atomic_load(&c.bus[1].peak));
    a.channel=1;assert(publish(&c,&a)&&consume(&c,1,&b)&&b.us==a.us);
    uint8_t wire[WIRE_MAX];assert(!encode(&b,wire,85));assert(encode(&b,wire,86)==86);
    for(size_t i=0;i<sizeof wire;i++)printf("%02x",wire[i]);
    puts("");
    atomic_store(&c.active,false);assert(!consume(&c,0,&b));
    reset_stopped(&c);atomic_store(&c.active,true);assert(!consume(&c,0,&b));
    for(int i=0;i<2;i++)assert(!atomic_load(&c.bus[i].peak)&&!atomic_load(&c.bus[i].drops));
    pthread_t th[2];unsigned ids[]={0,1},n[]={0,0};
    for(int i=0;i<2;i++)assert(!pthread_create(&th[i],NULL,producer,&ids[i]));
    while(n[0]+n[1]<200000)for(int i=0;i<2;i++)if(consume(&c,i,&b)){
        assert(b.channel==i&&b.us==n[i]&&b.data[63]==(uint8_t)n[i]);n[i]++;
    }
    for(int i=0;i<2;i++)assert(!pthread_join(th[i],NULL));
    for(int i=0;i<2;i++){
        unsigned high=atomic_load(&c.bus[i].peak);
        assert(high>=1 && high<=CAP);
    }
    printf("PASS dual SPSC, retry stress %u/%u consumed. Storage %zu bytes. No device I/O.\n",n[0],n[1],sizeof c);
}
