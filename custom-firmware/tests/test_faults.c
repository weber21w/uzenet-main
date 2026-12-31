#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "un_relay.h"
#include "un_diagnostics.h"
#define CONFIG_UN_FAULT_INJECTION 1
static unsigned sends;static uint8_t last[UV3_PACKET_MAX],last_to[6];static size_t last_n;static uint32_t now;
uint32_t ur_get32(const uint8_t *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
void ur_put32(uint8_t *p,uint32_t n){for(unsigned i=0;i<4;i++){p[i]=n;n>>=8;}}
static uint32_t un_now(void){return now;}
static void un_net_send_raw(const uint8_t *p,size_t n,const uint8_t *a){
    assert(n<=sizeof last);sends++;last_n=n;memcpy(last,p,n);memcpy(last_to,a,6);
}
#include "../firmware/un_fault.inc"
int main(void){
    enum {N=UV3_HEADER_SIZE+2+14+UV3_MAC_SIZE,PAD=UV3_HEADER_SIZE+8};
    uint8_t cfg[9]={1,0,0,0,1,0,1,10,0},p[UV3_PACKET_MAX]={0},sent[UV3_PACKET_MAX],addr[6]={1,2,3,4,5,6},other[6]={9};
    p[0]=UV3_VERSION_BITS;p[6]=1;p[UV3_HEADER_SIZE]=UV3_REC_INPUT;p[UV3_HEADER_SIZE+1]=14;p[PAD]=123;
    memcpy(sent,p,sizeof sent);
    assert(un_fault_config(cfg,9));un_net_send(p,N,addr);assert(!sends);
    cfg[6]=2;assert(un_fault_config(cfg,9));un_net_send(p,N,addr);assert(sends==2 && last_n==N && !memcmp(last,sent,N));
    cfg[6]=4;assert(un_fault_config(cfg,9));un_net_send(p,N,addr);
    assert(sends==3 && last_n==N && last[N-1]==1 && !memcmp(last,sent,N-1) && !memcmp(p,sent,sizeof sent));
    cfg[6]=8;assert(un_fault_config(cfg,9));sends=0;now=UINT32_MAX-4;
    un_net_send(p,N,addr);assert(!sends && un_fault_pending);un_fault_poll(4);assert(!sends);
    un_fault_poll(5);assert(sends==1 && !un_fault_pending && last_n==N);
    un_net_send(p,N,addr);p[PAD]++;un_net_send(p,N+1,other);
    assert(un_fault_overflow==1 && last[PAD]==124 && last_n==N+1 && !memcmp(last_to,other,6));
    un_fault_poll(5);assert(last_n==N && !memcmp(last,sent,N) && !memcmp(last_to,addr,6)); /* delay preserves original bytes */
    /* Largest datagram (piggybacked voice) through both copying faults. */
    memset(p+N,0x5a,sizeof p-N);un_net_send(p,sizeof p,addr);un_fault_poll(5);assert(last_n==sizeof p && !memcmp(last,p,sizeof p));
    cfg[6]=4;assert(un_fault_config(cfg,9));un_net_send(p,sizeof p,addr);
    assert(last_n==sizeof p && last[sizeof p-1]==0x5b && !memcmp(last,p,sizeof p-1));
    cfg[6]=1;assert(un_fault_config(cfg,9));sends=0;
    p[UV3_HEADER_SIZE]=UV3_REC_PING;p[UV3_HEADER_SIZE+1]=0;un_net_send(p,UV3_PACKET_MIN,addr);assert(!sends);
    p[UV3_HEADER_SIZE]=UV3_REC_LEAVE;un_net_send(p,UV3_PACKET_MIN,addr);assert(sends==1 && last_n==UV3_PACKET_MIN);
    UnFault a={.seed=23,.every=3,.mask=15},b=a;for(unsigned i=0;i<300;i++)assert(un_fault_next(&a)==un_fault_next(&b));
    uint8_t status[24];assert(un_fault_page(status) && status[20]==1);
    assert(a.affected==100);cfg[6]=16;assert(!un_fault_config(cfg,9));
    puts("PASS seeded faults: reproducible drop/duplicate/corrupt/delay, packet ownership, bounded queue, rollover and unfaulted LEAVE");
}
