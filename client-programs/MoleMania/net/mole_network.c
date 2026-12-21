/* Two-seat deterministic lockstep over the provisioned UzeNet v4 service. */
#include <string.h>
#include <uzebox.h>
#ifdef __AVR__
#include <avr/io.h>
#include <avr/pgmspace.h>
#else
#define PSTR(s) (s)
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif
#include "mole_network.h"
#include "mole_uart.h"
#include "un_minimal.h"
#include "un_cancel.h"
#include "../data/vs_compat.h"
#ifdef __AVR__
#include "uzenet_rom_identity.h"
#ifndef MOLE_ROM_BUILD
#define MOLE_ROM_BUILD 1
#endif
UZENET_ROM_IDENTITY_DEFINE(mole_identity,"MOLENET1",MOLE_ROM_BUILD);
#endif
static struct {
    UnMinimal serial;
    uint8_t request[25],pads[4];
    uint32_t seed;
    uint16_t sent_at,last_peer;
    uint8_t phase,op,seat,ready,have_pad,check_due,upload,uploaded;
    uint16_t preview[4];
    uint8_t preview_count,preview_prefix,preview_latched;
} net;
static uint16_t now(void) { return (uint16_t)(GetVsyncCounter()*17u); }
static void fail(void) { um_flow(&net.serial,0);net.phase=MOLE_NET_ERROR; }
uint8_t um_write(uint8_t byte) { return UartSendChar(byte)==0; }
static uint8_t request(uint8_t op,const uint8_t *args,uint8_t count) {
    if(net.serial.pending || net.serial.length) return 0;
    net.request[2]=op;
    if(count && args!=net.request+3) memcpy(net.request+3,args,count);
    if(!um_request(&net.serial,net.request,count)) return 0;
    net.op=op;net.sent_at=net.serial.since=now();return 1;
}
void MoleNetBegin(void) {
#ifdef __AVR__
    UZENET_ROM_IDENTITY_KEEP(mole_identity);
#endif
    memset(&net,0,sizeof(net));MoleUartSet9600();
    net.phase=MOLE_NET_ENTER;net.op=1;net.sent_at=now();net.preview_prefix=3;
    if(um_session_reusable) {MoleUartSet57600();net.op=0;um_reconnect(&net.serial,now(),13,2);}
}
static void bootstrap(uint16_t time) {
    const char *text=0;
    uint16_t age=(uint16_t)(time-net.sent_at);
    if(age>5000u) { fail();return; }
    while(!IsUartRxBufferEmpty()) {
        int16_t b=UartReadChar();
        if(b<0) break;
        if(net.op==8u && b=='>') net.ready=1;
        if(net.op==4u || net.op==7u) {
            uint8_t expected=pgm_read_byte(PSTR("\r\nOK\r\n")+net.uploaded);
            net.uploaded=(b==expected)?(uint8_t)(net.uploaded+1u):(b=='\r'?1u:0u);
            if(net.uploaded==6u) { net.ready=1;net.uploaded=0; }
        }
    }
    if(net.op==1u) { if(age<51u) return;text=PSTR("+++"); }
    else if(net.op==2u) {
        if(!MoleUartTxIdle()) return;
        net.op=3;net.sent_at=time;return;
    } else if(net.op==3u) { if(age<1105u) return;text=PSTR("AT\r\n"); }
    else if(net.op==4u) { if(!net.ready) return;text=PSTR("AT+UART_CUR=57600,8,1,0,0\r\n"); }
    else if(net.op==5u) {
        if(!MoleUartTxIdle()) return;
        if(!net.ready) { net.ready=1;net.last_peer=time; }
        if((uint16_t)(time-net.last_peer)<102u) return;
        MoleUartSet57600();net.ready=0;net.op=6;net.sent_at=time;return;
    } else if(net.op==6u) { text=PSTR("AT\r\n"); }
    else if(net.op==7u) { if(!net.ready) return;text=PSTR("AT+CIPSEND\r\n"); }
    else if(net.op==8u) {
        if(!net.ready || !MoleUartTxIdle()) return;
        MoleUartFlush();net.op=net.upload=net.uploaded=net.ready=0;
        um_reconnect(&net.serial,time,13u,2u);return;
    }
    if(!text) return;
    uint8_t b;
    while((b=pgm_read_byte(text+net.upload))!=0) {
        if(UartSendChar(b)!=0) return;
        ++net.upload;
    }
    net.upload=net.uploaded=net.ready=0;
    /* +++ -> drain, AT -> OK, UART_CUR -> drain, AT -> OK, CIPSEND -> prompt. */
    ++net.op;net.sent_at=time;
}

uint8_t MoleNetPhase(void) { return net.phase; }
uint8_t MoleNetSeat(void) { return net.seat; }
uint32_t MoleNetSeed(void) { return net.seed; }
uint8_t MoleNetPreviewCount(void) { return net.preview_count; }
uint16_t MoleNetPreviewInput(uint8_t index) { return net.preview[index]; }
static void accept(uint8_t length) {
    const uint8_t *v=net.serial.rx.data;
    /* The peer may finish END while our exit barrier reply is still pending.
     * Protocol error 9 means acknowledged, normal session termination. */
    if(net.phase==MOLE_NET_ENDING && length==4 && v[0]==UM_REPLY && v[2]==UM_ERROR && v[3]==9){
        net.phase=MOLE_NET_FINISHED;net.op=0;return;
    }
    if(length<3 || v[0]!=UM_REPLY || (v[2]&(UM_ERROR|UM_REPAIR)) || (v[2] && v[2]!=UM_OK)) {fail();return;}
    if(!v[2]) {net.op=0;return;} /* WAIT needs a fresh tag, never replay its cached response. */
    if(net.op==UM_START || net.op==UM_POLL) {
        if(length!=10 || (v[3]!=1 && v[3]!=2) || v[4]!=3 || v[5]!=2) {fail();return;}
        net.seat=v[3]-1;memcpy(&net.seed,v+6,4);net.phase=MOLE_NET_FENCE;
    } else if(net.op==UM_BARRIER) {
        if(length!=3) {fail();return;}
        if(net.phase==MOLE_NET_ENDING)net.ready=1;else net.phase=MOLE_NET_PLAY;
    } else if(net.op==UM_EXCHANGE) {
        if(length!=7 || net.have_pad) {fail();return;}
        memcpy(net.pads,v+3,4);net.have_pad=1;
    } else if(net.op==UM_END) {
        if(length!=3) {fail();return;}net.phase=MOLE_NET_FINISHED;
    } else if(net.op==UM_CHECK) {
        if(length!=3) {fail();return;}net.check_due=0;
    } else {fail();return;}
    net.last_peer=now();net.op=0;
}
void MoleNetPoll(void) {
    if(!net.phase || net.phase==MOLE_NET_ERROR) return;
    uint16_t time=now();
    if(net.phase==MOLE_NET_ENTER && net.op) {bootstrap(time);return;}
    um_flow(&net.serial,(uint8_t)(63u-UartUnreadCount()));um_poll(&net.serial,time,32);
    if(net.serial.phase==UM_FAULT) {fail();return;}
    uint8_t budget=64;
    while(budget-- && !IsUartRxBufferEmpty()) {
        int16_t b=UartReadChar();if(b<0) break;
        uint8_t n=um_byte(&net.serial,(uint8_t)b);if(n) accept(n);
        if(net.phase==MOLE_NET_ERROR) return;
    }
    um_flow(&net.serial,(uint8_t)(63u-UartUnreadCount()));
    if(net.serial.pending) {
        /* Matching may wait indefinitely; gameplay never advances on a lost peer. */
        if(net.phase!=MOLE_NET_MATCH && (uint16_t)(time-net.sent_at)>5000u) {fail();return;}
        if((uint16_t)(time-net.serial.since)>=250 && um_retry(&net.serial))net.serial.since=time;
        return;
    }
    if(net.serial.length || net.serial.phase!=UM_READY)return;
    if(net.phase==MOLE_NET_ENTER) {
        uint8_t *p=net.request;
        p[2]=UM_START;memcpy(p+3,"MOLENET1",8);
        uint32_t compat=MOLE_VS_COMPAT;memcpy(p+11,&compat,4);memset(p+15,0,4);
        p[19]=1;p[20]=2;p[21]=2|UM_DEFER;p[22]=3;p[23]=0;
        if(request(UM_START,p+3,21))net.phase=MOLE_NET_MATCH;
    } else if(net.phase==MOLE_NET_MATCH)request(UM_POLL,0,0);
    else if(net.phase==MOLE_NET_FENCE) {uint8_t label=1;request(UM_BARRIER,&label,1);}
    else if(net.phase==MOLE_NET_ENDING){
        if(net.ready)request(UM_END,0,0);
        else {uint8_t label=2;request(UM_BARRIER,&label,1);}
    }
    else if(net.check_due)request(UM_CHECK,net.request+3,8);
}
uint8_t MoleNetTake(uint16_t pads[2]) {
    if(net.phase!=MOLE_NET_PLAY || !net.have_pad)return 0;
    memcpy(pads,net.pads,4);net.have_pad=0;net.preview_latched=0;
    /* The fixed three-frame delay first returns three neutral grants. */
    if(net.preview_prefix)--net.preview_prefix;
    else if(net.preview_count){--net.preview_count;memmove(net.preview,net.preview+1,net.preview_count*2);}
    return 1;
}
void MoleNetSend(uint16_t pad) {
    if(net.phase!=MOLE_NET_PLAY || net.have_pad || net.check_due)return;
    if(net.preview_latched)pad=net.preview[net.preview_count-1];
    else if(net.preview_count==4){fail();return;}
    if(request(UM_EXCHANGE,(const uint8_t *)&pad,2) && !net.preview_latched){
        net.preview[net.preview_count++]=pad;net.preview_latched=1;
    }
}
void MoleNetCheck(uint32_t frame,uint32_t hash) {
    if(net.phase!=MOLE_NET_PLAY || net.serial.pending || net.serial.length)return;
    memcpy(net.request+3,&frame,4);memcpy(net.request+7,&hash,4);net.check_due=1;
}
void MoleNetEnd(void) {
    /* An exit barrier retains delayed inputs until both peers reach the same
     * completed boundary. END then drains session termination before cancel. */
    if(net.phase==MOLE_NET_PLAY){net.check_due=net.ready=0;net.phase=MOLE_NET_ENDING;}
}
void MoleNetClose(void) {
    if(!net.phase)return;
#ifdef __AVR__
    if(UM_CANCEL_KERNEL(&net.serial,63)) {net.phase=MOLE_NET_OFF;return;}
#endif
    um_abort(&net.serial);
#ifdef __AVR__
    PORTD&=(uint8_t)~_BV(PD3);DDRD|=_BV(PD3);WaitVsync(2);DDRD&=(uint8_t)~_BV(PD3);
#endif
    MoleUartSet9600();net.phase=MOLE_NET_OFF;
}
