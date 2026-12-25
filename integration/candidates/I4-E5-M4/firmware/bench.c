// Memory-only endpoint. No peripheral access or vehicle write command.
#include "bench.h"
#include <string.h>
int e2_permit(unsigned mode,unsigned loom,unsigned mv,unsigned usb,unsigned id,unsigned checked){
    // Bench profile selector: mv = fixture BAT measurement, not uncorrected PROT.
    static const unsigned ohm[]={10000,47000,120000,270000,560000};
    static const unsigned mask[]={0x3f,0x11,1,16,3};
    if(!checked || mode>=6 || loom>=5 || !(mask[loom]&(1u<<mode)))return 0;
    if(mv<10500 || mv>15500 || usb<4750 || usb>5250)return 0;
    unsigned expected=mv*10000u/(110000u+ohm[loom]);
    return id>=expected*94/100 && id<=expected*106/100;
}
static uint8_t sum8(const uint8_t *p,size_t n){
    uint8_t s=0; while(n--)s+=*p++;return s;
}
int e2_tx(unsigned m,const uint8_t *p,size_t n,uint8_t *f,size_t cap,int resp){
    if(!p||!f||!n||n>62||m>5||cap<80)return -1;
    if(m<4){
        if(!(m&1)&&n>7)return -2;
        if(n<=7){f[0]=n;memcpy(f+1,p,n);return n+1;}
        static const uint8_t sizes[]={12,16,20,24,32,48,64};
        size_t i=0;while(sizes[i]<n+2)i++;
        memset(f,0,sizes[i]);f[1]=n;memcpy(f+2,p,n);return sizes[i];
    }
    if(m==4){
        const uint8_t h[]={2,253,128,1,0,0,0,(uint8_t)(n+4),14,128,18,52};
        memcpy(f,h,12);if(resp){memcpy(f+8,h+10,2);memcpy(f+10,h+8,2);}
        memcpy(f+12,p,n);return n+12;
    }
    f[0]=128|n;f[1]=resp?241:17;f[2]=resp?17:241;
    memcpy(f+3,p,n);f[n+3]=sum8(f,n+3);return n+4;
}
int e2_rx(unsigned m,const uint8_t *f,size_t n,uint8_t *p,size_t cap,int resp){
    if(!p||!f||n<2||n>80||m>5)return -1;
    size_t off,len;
    if(m<4){off=f[0]?1:2;len=f[off-1];}
    else if(m==4){if(n<13)return -1;off=12;len=n-12;}
    else {if(n<5)return -1;off=3;len=n-4;}
    if(len>cap||off+len>n)return -1;
    // Accept only this fixture's canonical PDU, addressing and padding.
    uint8_t chk[80];
    if(e2_tx(m,f+off,len,chk,sizeof chk,resp)!=(int)n || memcmp(chk,f,n))return -1;
    memcpy(p,f+off,len);return len;
}
int e2_test(void){
    const uint8_t q[]={0x22,0xf1,0x90},a[]={0x62,0xf1,0x90,'E','2'};
    uint8_t packet[80],data[64];
    for(unsigned m=0;m<6;m++){
        if(!e2_permit(m,0,12000,5000,1000,1)||e2_permit(m,0,12000,5000,0,1))return -1;
        int n=e2_tx(m,q,sizeof q,packet,80,0);
        if(n<1||e2_rx(m,packet,n,data,64,0)!=3||memcmp(data,q,3))return -2;
        n=e2_tx(m,a,sizeof a,packet,80,1);
        if(n<1||e2_rx(m,packet,n,data,64,1)!=5||memcmp(data,a,5))return -3;
    }
    return 0;
}
