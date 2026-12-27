/* Portable wire/lifecycle fixtures. These do not implement or measure gameplay. */
#include <assert.h>
#include <stdio.h>
#include "src/net/network.c"

static uint8_t queue[512],wire_budget=255,pin=1,down,fault,enabled;
static unsigned head,tail,resets,starts,bauds,cancels,busy,configures,not_ready=1;
static uint16_t clock_ms,divisor;
static UnRx outbound;
void un_put(uint8_t b){assert(head-tail<sizeof queue);queue[head++%sizeof queue]=b;}
static void reply(uint8_t type,const uint8_t *p,uint8_t n){un_send(type,p,n);}
void um_drive(uint8_t low){down=low;}
uint8_t um_pin(void){return pin;}
uint8_t um_write(uint8_t b){
    if(!wire_budget)return 0;
    wire_budget--;
    uint8_t n=un_receive(&outbound,b),*p=outbound.data;
    if(n){
        if(p[0]==UN_SET_BAUD){
            assert(n==7&&p[5]==12&&p[6]==UN_SET_BAUD_FLAG_LINK_START);
            uint8_t v[]={0,0xc2,1,0,12};reply(UN_SET_BAUD_REPLY,v,5);bauds++;
        }else if(p[0]==UM_REQUEST&&p[2]==UM_START){
            assert(n==24&&memcmp(p+3,"OWSTAGE1",8)==0);
            assert(p[19]==2&&p[20]==4&&p[21]==0xc2&&p[22]==(UM_AUTO_DELAY|4)&&!p[23]);
            if(not_ready){uint8_t v[]={p[1],UM_ERROR,3};assert(p[1]==1);not_ready=0;reply(UM_REPLY,v,3);return 1;}
            if(!starts)assert(p[1]==2); /* Fresh tag after TLS NOT_READY. */
            uint8_t v[]={p[1],UM_OK,3,15,2,0x12,0x34,0x56,0x78};reply(UM_REPLY,v,9);starts++;
        }else if(p[0]==UM_REQUEST&&p[2]==UM_EXCHANGE){
            assert(n==7);uint8_t v[]={p[1],UM_OK,120,72,1,2,160,64,2,6};reply(UM_REPLY,v,10);
        }else if(p[0]==UN_CANCEL){
            assert(n==1);uint8_t v=++cancels<=busy?0:1;reply(UN_CANCEL_REPLY,&v,1);
        }else assert(!"unexpected wire request");
    }
    return 1;
}
int16_t WolfTestReceive(void){return tail==head?-1:queue[tail++%sizeof queue];}
uint8_t WolfTestFree(void){return 127;}
uint8_t WolfTestFaults(void){return fault;}
void WolfTestEnable(uint8_t v){enabled=v;}
void WolfTestReset(uint8_t held){assert(!down);if(held)resets++;}
void WolfTestConfigure(uint16_t v){divisor=v;configures++;head=tail=0;fault=0;}
uint16_t WolfTestMillis(void){return clock_ms;}
void WolfTestWait(void){clock_ms+=17;wire_budget=255;}
static void poll(unsigned count){while(count--){wire_budget=1;WolfNetPoll(clock_ms++);}}
static void room(void){
    for(unsigned i=0;i<1000&&wolf_net_state!=WNET_ROOM;i++)poll(1);
    assert(wolf_net_state==WNET_ROOM&&entry==3&&divisor==30&&enabled);
    assert(!wolf_net_error&&pad.phase==UMP_ROOM&&!wolf_serial.pending&&!wolf_serial.length);
}
int main(void){
    WolfNetStart(clock_ms);
    assert(!resets&&divisor==372&&entry==0); /* Warm BL6 probe does not reset Wi-Fi. */
    wolf_serial.phase=UM_READY;room();assert(bauds==1&&starts==1);
    WolfInput local={120,72,1,2},pair[2];uint8_t got=0;
    for(unsigned i=0;i<100&&!got;i++){
        wire_budget=1;got=WolfNetStep(&local,pair,clock_ms++);
    }
    assert(got&&wolf_net_frame==1&&!memcmp(pair,&local,4));
    assert(pair[1].x==160&&pair[1].reserved==6);
    /* Drain an encoded retry before borrowing CANCEL's stack buffer. */
    wire_budget=0;WolfNetStep(&local,pair,clock_ms++);assert(wolf_serial.length);
    wire_budget=1;busy=2;WolfNetStop();
    assert(wolf_net_state==WNET_OFF&&um_session_reusable&&!resets&&cancels==3);
    assert(!wolf_net_flow_pause&&!enabled&&wolf_serial.phase==UM_FAULT);
    WolfNetStart(clock_ms);assert(entry==3&&divisor==30&&wolf_serial.phase==UM_READY);
    room();assert(bauds==1&&starts==2&&!resets); /* No entry pulse or baud switch on reuse. */
    /* The endpoint never says READY: bounded cancellation falls back to reset. */
    busy=1000;wire_budget=255;unsigned before=resets;WolfNetStop();
    assert(!um_session_reusable&&resets==before+1);
    /* Entry failure retries the legacy 115200 boot profile, then cold 9600. */
    WolfNetStart(clock_ms);wolf_serial.phase=UM_FAULT;poll(1);
    assert(wolf_net_state==WNET_RESET&&attempt==1&&!down);
    clock_ms+=34;poll(1);clock_ms+=1000;poll(1);
    assert(divisor==30&&entry==3&&pad.phase==UMP_ENTER);
    wolf_serial.phase=UM_READY;room();assert(bauds==1&&starts==3);
    busy=cancels;wire_budget=255;WolfNetStop();
    um_session_reusable=0;WolfNetStart(clock_ms);
    wolf_serial.phase=UM_FAULT;poll(1);clock_ms+=34;poll(1);clock_ms+=1000;poll(1);
    wolf_serial.phase=UM_FAULT;poll(1);assert(attempt==2);
    clock_ms+=34;poll(1);clock_ms+=1000;poll(1);
    assert(divisor==372&&entry==0);wolf_serial.phase=UM_READY;room();assert(bauds==2);
    /* Invalid controller metadata never grants a world update. */
    pad.phase=UMP_RUN;wolf_serial.rx.data[3]=7;wolf_serial.length=0;
    assert(!WolfNetStep(&local,pair,clock_ms++));assert(wolf_net_error==8&&wolf_net_state==WNET_FAILED);
    puts("Warm entry, negotiated baud, fragmented TX, fresh START after NOT_READY, confirmed inputs, busy cancellation, reuse, timeout and legacy/cold fallback passed");
}
