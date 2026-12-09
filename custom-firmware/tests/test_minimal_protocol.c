/* Real AVR transport + ESP UART session/game handlers, small modeled rings.
 * Existing UDP suites test the network; this checks the actual serial seam. */
#include "un_minimal.h"
#include "un_session.h"
#include "un_game.h"
#include "un_endpoint.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static UnEndpoint endpoint;static uint8_t body[26];
static UnMinimal avr;static UnSession esp;static UnTrigger trigger;static UrClient client;static UrGame game;
static uint8_t rx[32],tx[4],esp_out[54],reply[26],avr_low,ack_low;
static unsigned rh,rt,th,tt,out_used,out_pos,reply_n,now,ack_end,peak,pauses;
static int damage_reply;
void um_drive(uint8_t low){if(avr_low && !low && avr.phase>=UM_ENTRY)pauses++;avr_low=low;}
uint8_t um_pin(void){return !avr_low && !ack_low;}
uint8_t um_write(uint8_t b){unsigned next=(th+1)&3;if(next==tt)return 0;tx[th]=b;th=next;return 1;}
void un_put(uint8_t b){assert(out_used<sizeof(esp_out));esp_out[out_used++]=b;}
uint8_t un_session_extension(uint8_t type,const uint8_t *p,uint8_t n){if(type!=UE_REQUEST)return 0;ue_command(&endpoint,&game,&client,p,n,now);return 1;}
static void step(void){
    static unsigned tail;
    now++;
    if(now%16==0)um_poll(&avr,(uint16_t)now,3);
    um_flow(&avr,31-((rh-rt)&31));
    if(!esp.active && !ack_end && un_trigger_sample(&trigger,um_pin(),now)){
        ack_low=1;ack_end=now+40;
    }
    if(ack_end && ack_low && now>=ack_end){ack_low=0;un_session_enter(&esp);}
    /* Match the firmware's single reply slot: defer parsing new commands
     * while an older reply is staged or stalled by AVR readiness. */
    if(esp.active && !out_used && th!=tt){
        uint8_t b=tx[tt];tt=(tt+1)&3;(void)un_session_byte(&esp,b);
        if(out_used && damage_reply){esp_out[out_used-2]^=1;damage_reply=0;}
    }
    if(out_pos<out_used && (avr_low || tail)){
        if(tail)tail--;
        unsigned next=(rh+1)&31;assert(next!=rt);rx[rh]=esp_out[out_pos++];rh=next;
        unsigned count=(rh-rt)&31;if(count>peak)peak=count;
        uint8_t was=avr_low;um_flow(&avr,31-count);
        if(was && !avr_low)tail=avr.reserve;
        if(out_pos==out_used)out_pos=out_used=0;
    }
    /* Deliberately slow foreground consumption while video ticks continue. */
    if(now%7==0 && rh!=rt){
        uint8_t b=rx[rt];rt=(rt+1)&31;unsigned n=um_byte(&avr,b);
        if(n){assert(!reply_n);memcpy(reply,avr.rx.data,n);reply_n=n;}
        um_flow(&avr,31-((rh-rt)&31));
    }
    assert(avr.phase!=UM_FAULT);
}
static void exchange(uint8_t op,const uint8_t *p,unsigned n){
    body[2]=op;if(n)memcpy(body+3,p,n);
    assert(!reply_n && um_request(&avr,body,n));
    unsigned end=now+4000;while(!reply_n && now<end)step();
    assert(reply_n && reply[0]==UE_REPLY && !avr.pending);
}
uint8_t ue_start(const uint8_t config[19],uint32_t time){(void)config;(void)time;return 0;}
int main(void){
    esp.capabilities=255;esp.tx_batch=12;ue_reset(&endpoint);um_start(&avr,0,13,2);
    while(avr.phase!=UM_READY && now<2000)step();
    assert(avr.phase==UM_READY && esp.active);
    uc_reset(&client);ug_reset(&game);client.state=UC_READY;client.protocol=UR_PROFILE;
    assert(ur_history_init(&client.history,3,1,2));
    uint8_t config[21]={0};exchange(UE_START,config,21);assert(reply_n==10);reply_n=0;
    uint8_t tick[2]={0x7e,0x7d};exchange(UE_EXCHANGE,tick,2);
    assert(reply_n==3 && !(reply[2]&UE_OK));reply_n=0;
    uint8_t pads[8]={0,0,0x7d,0x7e},pace[8]={1};
    assert(ur_merge(&client.history,0,2,pads));assert(up_receive(&client,1,2,0,0,pace,now));
    exchange(UE_EXCHANGE,tick,2);assert((reply[2]&UE_OK) && reply[5]==0x7d && reply[6]==0x7e);reply_n=0;
    uint8_t chat[32]={3,24,0,24,1};memset(chat+8,0x7e,24);
    assert(uo_receive(&client,1,2,0,1,chat,now));
    body[2]=UE_CHAT_READ;damage_reply=1;assert(um_request(&avr,body,0));
    unsigned end=now+1000;while(now<end)step();assert(!reply_n && !avr.length && !out_used && th==tt && rh==rt);
    assert(um_retry(&avr));end=now+4000;while(!reply_n && now<end)step();
    assert(reply_n==22 && reply[2]==UE_OK && reply[6]==24 && reply[7]==0);
    assert(!memcmp(reply+8,chat+8,14));reply_n=0;
    exchange(UE_CHAT_NEXT,0,0);assert(reply_n==18 && !memcmp(reply+8,chat+22,10));reply_n=0;
    exchange(UE_CHAT_NEXT,0,0);assert(!uo_pending(&client));reply_n=0;
    assert(peak<32 && pauses && avr.phase==UM_READY);
    printf("PASS: v4 AVR-to-ESP PA7/session/endpoint integration; 4-byte TX ring, 32-byte RX ring, peak %u, %u pauses, WAIT/RUN and CRC retry retained chat\n",peak,pauses);
}
