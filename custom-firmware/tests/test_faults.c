#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "un_relay.h"
#include "un_diagnostics.h"
#define CONFIG_UN_FAULT_INJECTION 1
static unsigned sends;static uint8_t last[UR_PACKET_MAX];static uint32_t now;
uint32_t ur_get32(const uint8_t *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
void ur_put32(uint8_t *p,uint32_t n){for(unsigned i=0;i<4;i++){p[i]=n;n>>=8;}}
static uint32_t un_now(void){return now;}
static void un_net_send_raw(const uint8_t *p,const uint8_t *a){(void)a;sends++;memcpy(last,p,UR_SIZE(p));}
#include "../firmware/un_fault.inc"
int main(void){
    uint8_t cfg[9]={1,0,0,0,1,0,1,10,0},p[UR_PACKET_MAX]={0},addr[6]={0};
    p[4]=UR_INPUT;p[23]=1;p[40]=123;
    assert(un_fault_config(cfg,9));un_net_send(p,addr);assert(!sends);
    cfg[6]=2;assert(un_fault_config(cfg,9));un_net_send(p,addr);assert(sends==2);
    cfg[6]=4;assert(un_fault_config(cfg,9));un_net_send(p,addr);assert(last[47]==1 && p[47]==0);
    cfg[6]=8;assert(un_fault_config(cfg,9));sends=0;now=UINT32_MAX-4;
    un_net_send(p,addr);assert(!sends && un_fault_pending);un_fault_poll(4);assert(!sends);
    un_fault_poll(5);assert(sends==1 && !un_fault_pending);
    un_net_send(p,addr);p[40]++;un_net_send(p,addr);assert(un_fault_overflow==1 && last[40]==124);
    un_fault_poll(5);assert(last[40]==123); /* delay preserves original bytes */
    p[4]=UR_LEAVE;cfg[6]=1;assert(un_fault_config(cfg,9));sends=0;un_net_send(p,addr);assert(sends==1);
    UnFault a={.seed=23,.every=3,.mask=15},b=a;for(unsigned i=0;i<300;i++)assert(un_fault_next(&a)==un_fault_next(&b));
    uint8_t status[24];assert(un_fault_page(status) && status[20]==1);
    assert(a.affected==100);cfg[6]=16;assert(!un_fault_config(cfg,9));
    puts("PASS seeded faults: reproducible drop/duplicate/corrupt/delay, packet ownership, bounded queue, rollover and unfaulted LEAVE");
}
