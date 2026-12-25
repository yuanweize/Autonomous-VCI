#include "loop.h"
#include "board_id.h"
#include "bench.h"
#include <stdio.h>
#include <string.h>
// One complete bounded record. P = payload to frame list, U = inverse.
// Classic mode uses a single FC(CTS) under a synthetic zero-delay peer.
static int pack(unsigned m,int r,const uint8_t *p,size_t n,uint8_t *o){
    if(n==0||n>62) return -1;
    if(m>=4||(m&1)||n<=7) return e2_tx(m,p,n,o,80,r);
    o[0]=16; o[1]=(uint8_t)n; memcpy(o+2,p,6);
    o[8]=48; o[9]=o[10]=0;
    size_t i=6,j=11;
    for(int sn=1;i<n;sn++){
        size_t z=n-i<7?n-i:7;
        o[j++]=(uint8_t)(32+sn); memcpy(o+j,p+i,z); i+=z; j+=z;
    }
    return (int)j;
}
static int unpack(unsigned m,int r,const uint8_t *p,size_t n,uint8_t *o){
    if(!n||n>80) return -1;
    if(m>=4||(m&1)||p[0]!=16)return e2_rx(m,p,n,o,62,r);
    if(n<14||p[1]<=7||p[1]>62||p[8]!=48||p[9]||p[10])return -1;
    size_t left=p[1]-6;
    if(n!=11+left+(left+6)/7)return -1;
    memcpy(o,p+2,6);
    size_t i=11,j=6;
    for(int sn=1;left;sn++){
        if(p[i++]!=32+sn)return -1;
        size_t z=left<7?left:7;
        memcpy(o+j,p+i,z);i+=z;j+=z;left-=z;
    }
    return (int)j;
}
static const char hex[]="0123456789abcdef";
static void run(const char *s,size_t n){
    uint8_t buf[80],out[80];char reply[164]="OK ";
    if(n==2&&!memcmp(s,"ID",2)){puts("SIM " E2_SHA);return;}
    if(n<5||n>163||!(n&1)||s[1]<'0'||s[1]>'5'||s[2]<'0'||s[2]>'1')goto fail;
    for(size_t i=3;i<n;i+=2){
        const char *a=strchr(hex,s[i]),*b=strchr(hex,s[i+1]);
        if(!a||!b||!s[i]||!s[i+1])goto fail;
        buf[(i-3)/2]=(uint8_t)((a-hex)*16+(b-hex));
    }
    int z;
    if(s[0]=='P')z=pack(s[1]-'0',s[2]-'0',buf,(n-3)/2,out);
    else if(s[0]=='U')z=unpack(s[1]-'0',s[2]-'0',buf,(n-3)/2,out);
    else goto fail;
    if(z<1||z>80)goto fail;
    for(int i=0;i<z;i++){reply[3+i*2]=hex[out[i]>>4];reply[4+i*2]=hex[out[i]&15];}
    puts(reply);return;
fail:puts("ERR");
}
void e2_console_byte(int c){
    static char line[163];static size_t used;static int drop;
    if(c=='\n'){
        if(drop)puts("ERR");else run(line,used);
        used=0;drop=0;fflush(stdout);
    }else if(c<32||c>126||used>=sizeof line)drop=1;
    else line[used++]=(char)c;
}
#ifdef HOST_LAB
int main(void){
    int c;
    while((c=getchar())!=EOF)e2_console_byte(c);
    return ferror(stdin)?1:0;
}
#endif
