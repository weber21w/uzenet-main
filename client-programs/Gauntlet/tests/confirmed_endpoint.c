/* Game policy + production ESP endpoint. Ticket/peer delivery are fixtures;
 * this test does not contact Room or exercise the initial world barrier. */
#include "confirmed.h"
#include "un_endpoint.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static GnConfirmed policy;static UnMinimal serial;static UnEndpoint endpoint;
static UrClient client;static UrGame game;static UnRx parser;
static uint8_t tx[64],rx[64];static unsigned nt,nr;static uint32_t now;
void um_drive(uint8_t low){(void)low;}
uint8_t um_pin(void){return 1;}
uint8_t um_write(uint8_t b){assert(nt<sizeof tx);tx[nt++]=b;return 1;}
void un_put(uint8_t b){assert(nr<sizeof rx);rx[nr++]=b;}
uint8_t ue_start(const uint8_t cfg[19],uint32_t time){
    (void)time;assert(!memcmp(cfg,"GAUNTLET",8));client.state=UC_TICKET;return 0;
}
static void receive(void){
    for(unsigned i=0;i<nr;++i){uint8_t n=um_byte(&serial,rx[i]);if(n)GnAccept(&policy,&serial,n);}
    nr=0;assert(policy.phase!=GN_FAILED);
}
static void transmit(void){
    nt=0;um_poll(&serial,(uint16_t)now,100);assert(!serial.length);
    for(unsigned i=0;i<nt;++i){
        uint8_t n=un_receive(&parser,tx[i]);
        if(n){assert(parser.data[0]==UM_REQUEST);ue_command(&endpoint,&game,&client,parser.data+1,n-1,now);}
    }
}
static uint16_t input(unsigned tick,unsigned seat){return (uint16_t)(tick*71+seat*317+1);}
static uint32_t run(unsigned seat,unsigned delay){
    memset(&serial,0,sizeof serial);memset(&policy,0,sizeof policy);memset(&parser,0,sizeof parser);
    ue_reset(&endpoint);uc_reset(&client);ug_reset(&game);nr=nt=now=0;serial.phase=UM_READY;
    assert(GnMatch(&policy,&serial,0x12345678,0,delay));transmit();receive();
    assert(ur_history_init(&client.history,3,1u<<seat,2));client.state=UC_READY;
    now=20;ue_service(&endpoint,&game,&client,now);receive();
    assert(policy.phase==GN_ROOM && policy.seat==seat && endpoint.delay==delay);
    unsigned remote=seat^1;client.pace.peer[remote].mask=1u<<remote;
    client.peers[remote].known=1;client.peers[remote].mask=1u<<remote;
    /* World synchronization/barrier tested separately; start at its outcome. */
    policy.phase=GN_READY;uint32_t hash=0;
    for(unsigned f=0;f<600;++f){
        now=f*17+30;client.history.floor=client.acked=client.released;
        client.pace.peer[remote].seen_at=now;client.pace.peer[remote].frame=f;
        assert(GnSubmit(&policy,&serial,input(f,seat)));transmit();receive();
        uint16_t a,b;assert(!GnTake(&policy,&serial,&a,&b));
        /* Remote input arrives later. Its timeline has the SAME delay. */
        uint8_t pads[8]={0};uint16_t expected=f<delay?0:input(f-delay,remote);
        pads[2*remote]=expected;pads[2*remote+1]=expected>>8;
        assert(ur_merge(&client.history,f,1u<<remote,pads));
        ue_service(&endpoint,&game,&client,now+3);
        if(f%71==0){ /* Lost UART reply: re-encode the identical transaction. */
            nr=0;assert(um_retry(&serial));transmit();
        }
        receive();assert(GnTake(&policy,&serial,&a,&b));
        assert(a==(f<delay?0:input(f-delay,0)) && b==(f<delay?0:input(f-delay,1)));
        assert(endpoint.frame==f && !GnTake(&policy,&serial,&a,&b));
        hash=hash*33+a*17+b;GnComplete(&policy);assert(policy.frame==f+1);
    }
    return hash;
}
int main(void){
    for(unsigned delay=0;delay<=8;++delay)assert(run(0,delay)==run(1,delay));
    puts("production ESP endpoint: both seats, delays 0..8, 10800 updates, lost replies/tag wrap; passed");
    return 0;
}
