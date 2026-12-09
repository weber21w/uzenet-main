/* Real AVR transport + ESP UART session/game handlers, small modeled rings.
 * Existing UDP suites test the network; this checks the actual serial seam. */
#include "un_serial.h"
#include "un_session.h"
#include "un_game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static UnSerial avr;static UnSession esp;static UnTrigger trigger;static UrClient client;static UrGame game;
static uint8_t rx[32],tx[4],esp_out[54],reply[26],avr_low,ack_low;
static unsigned rh,rt,th,tt,out_used,out_pos,reply_n,now,ack_end,peak,pauses;
static int damage_reply;
void un_serial_drive(uint8_t low){if(avr_low && !low && avr.phase>=US_ENTERED)pauses++;avr_low=low;}
uint8_t un_serial_pin_high(void){return !avr_low && !ack_low;}
uint8_t un_serial_write(uint8_t b){unsigned next=(th+1)&3;if(next==tt)return 0;tx[th]=b;th=next;return 1;}
void un_put(uint8_t b){assert(out_used<sizeof(esp_out));esp_out[out_used++]=b;}
uint8_t un_session_extension(uint8_t type,const uint8_t *p,uint8_t n){return ug_command(&game,&client,type,p,n,now);}
static void step(void){
    static unsigned tail;
    now++;
    if(now%16==0)un_serial_poll(&avr,(uint16_t)now,3);
    un_serial_flow(&avr,31-((rh-rt)&31));
    if(!esp.active && !ack_end && un_trigger_sample(&trigger,un_serial_pin_high(),now)){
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
        uint8_t was=avr_low;un_serial_flow(&avr,31-count);
        if(was && !avr_low)tail=avr.reserve;
        if(out_pos==out_used)out_pos=out_used=0;
    }
    /* Deliberately slow foreground consumption while video ticks continue. */
    if(now%7==0 && rh!=rt){
        uint8_t b=rx[rt];rt=(rt+1)&31;unsigned n=un_serial_byte(&avr,b);
        if(n){assert(!reply_n);memcpy(reply,avr.rx.data,n);reply_n=n;}
        un_serial_flow(&avr,31-((rh-rt)&31));
    }
    assert(avr.phase!=US_FAULT);
}
static void exchange(uint8_t type,const uint8_t *p,unsigned n){
    assert(!reply_n && un_serial_request(&avr,type,p,n));
    unsigned end=now+4000;while(!reply_n && now<end)step();
    assert(reply_n && reply[0]==(type|128));assert(un_serial_complete(&avr));
}
int main(void){
    memset(&esp,0,sizeof(esp));esp.capabilities=255;esp.tx_batch=12;
    un_serial_start(&avr,0,13,2);
    while(avr.phase!=US_READY && now<2000)step();
    assert(avr.phase==US_READY && esp.active && avr.capabilities==255);
    uc_reset(&client);ug_reset(&game);client.state=UC_READY;client.protocol=UR_PROFILE;
    assert(ur_history_init(&client.history,3,1,2));
    uint8_t play[5]={0};exchange(UN_PLAY,play,5);assert(reply_n==7);reply_n=0;
    uint8_t tick[5]={0,0,0,0x7e,0x7d};exchange(UN_TICK,tick,5);
    assert(reply_n==7 && (reply[2]&15)==1 && !(reply[2]&UN_FRAME_RUN));reply_n=0;
    uint8_t pads[8]={0,0,0x7d,0x7e},pace[8]={1};
    assert(ur_merge(&client.history,0,2,pads));assert(up_receive(&client,1,2,0,0,pace,now));
    exchange(UN_TICK,tick,5);assert((reply[2]&0x8f)==0x83 && reply[5]==0x7d && reply[6]==0x7e);reply_n=0;
    /* A complete incoming message appears only as a flag in a game record. */
    uint8_t chat[32]={3,24,0,24,1};memset(chat+8,0x7e,24);
    assert(uo_receive(&client,1,2,0,1,chat,now));
    exchange(UN_READ,tick,1);assert(reply_n==7 && (reply[2]&UN_FRAME_OOB));reply_n=0;
    uint8_t read[3]={4,0,14};damage_reply=1;
    assert(un_serial_request(&avr,UN_OOB_READ,read,3));
    unsigned end=now+1000;while(now<end)step();assert(!reply_n && !avr.tx_phase && !out_used && th==tt && rh==rt);
    assert(un_serial_retry(&avr));end=now+4000;while(!reply_n && now<end)step();
    assert(reply_n==25 && reply[1]==1 && ur_get32(reply+2)==1 && reply[9]==24 && reply[10]==0);
    assert(!memcmp(reply+11,chat+8,14));assert(un_serial_complete(&avr));reply_n=0;
    read[0]=1;read[1]=14;exchange(UN_OOB_READ,read,3);assert(reply_n==21 && !memcmp(reply+11,chat+22,10));reply_n=0;
    uint8_t ack[5]={1,1};exchange(UN_OOB_ACK,ack,5);assert(!uo_pending(&client));reply_n=0;
    exchange(UN_OOB_ACK,ack,5);reply_n=0; /* ACK reply retry cannot discard a new message */
    assert(peak<32 && pauses && avr.phase==US_READY);
    printf("PASS: AVR-to-ESP PA7/session/game/OOB integration; 4-byte TX ring, 32-byte RX ring, peak %u, %u pauses, WAIT/RUN and CRC retry retained chat\n",peak,pauses);
    return 0;
}
