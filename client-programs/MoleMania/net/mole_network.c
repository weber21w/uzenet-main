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
    uint8_t request[26];
    uint32_t seed,produced,accepted,consumed,remote_until,check_frame,check_hash;
    uint16_t local_ring[8],remote_ring[8];
    uint16_t sent_at,upload_at; /* sent_at: last request, or last word from the module */
    uint8_t phase,op,error,seat,ready,check_due,dirty;
    uint16_t preview[4];
    uint8_t preview_count,preview_prefix,preview_latched;
} net;
static uint16_t now(void) { return (uint16_t)(GetVsyncCounter()*17u); }
static void fail(uint8_t err) { um_flow(&net.serial,0);net.error=err;net.phase=MOLE_NET_ERROR; }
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
    memset(&net,0,sizeof(net));
    net.phase=MOLE_NET_ENTER;net.sent_at=now();net.preview_prefix=3;
    if(um_session_reusable) {
        MoleUartSet57600();net.op=0;um_reconnect(&net.serial,net.sent_at,13,2);
    } else {
        MoleUartSet9600();net.op=1;um_start(&net.serial,net.sent_at,13,2);
    }
}

uint8_t MoleNetPhase(void) { return net.phase; }
uint8_t MoleNetError(void) { return net.error; }
uint8_t MoleNetSeat(void) { return net.seat; }
uint32_t MoleNetSeed(void) { return net.seed; }
uint8_t MoleNetPreviewCount(void) { return net.preview_count; }
uint16_t MoleNetPreviewInput(uint8_t index) { return net.preview[index]; }
static void accept(uint8_t length) {
    const uint8_t *v=net.serial.rx.data;
    if(net.phase==MOLE_NET_ENTER && net.op==2u) {
        if(v[0]==UN_SET_BAUD_REPLY && length==6u) {
            net.op=3u;net.sent_at=now();um_flow(&net.serial,0);return;
        }
        fail(2);return;
    }
    /* The peer may finish END while our exit barrier reply is still pending.
     * Protocol error 9 means acknowledged, normal session termination. */
    if(net.phase==MOLE_NET_ENDING && length==4 && v[0]==UM_REPLY && v[2]==UM_ERROR && v[3]==9){
        net.phase=MOLE_NET_FINISHED;net.op=0;return;
    }
    if(v[0]==UN_INPUT_SLIM_FRAME) {
        if(net.phase==MOLE_NET_ENDING)return; /* only the exit replies matter now */
        if(length<4u || (v[1]&UM_ERROR) || !(v[1]&UM_OK)) {
            fail((length>=3u && (v[1]&UM_ERROR) && v[2]) ? v[2] : 4u); return;
        }
        uint8_t count=(uint8_t)((length-4u)/2u);
        if(length!=(uint8_t)(4u+count*2u)) { fail(5); return; }
        int8_t da=(int8_t)(v[2]-(uint8_t)net.accepted);
        if(da>0 && net.accepted+(uint8_t)da<=net.produced) net.accepted+=(uint8_t)da;
        int8_t db=(int8_t)(v[3]-(uint8_t)net.consumed);
        uint32_t first=(db<0)?((net.consumed>=(uint8_t)(-db))?(net.consumed-(uint8_t)(-db)):0u):(net.consumed+(uint8_t)db);
        for(uint8_t i=0;i<count;i++) {
            uint32_t f=first+i;
            if(f<net.consumed || f-net.consumed>=8u) continue;
            memcpy(&net.remote_ring[f&7u],v+4u+i*2u,2);
            if(f==net.remote_until) net.remote_until++;
        }
        net.sent_at=now();
        return;
    }
    if(length<3 || v[0]!=UM_REPLY || (v[2]&(UM_ERROR|UM_REPAIR)) || (v[2] && v[2]!=UM_OK)) {
        fail((length>=4 && v[0]==UM_REPLY && (v[2]&UM_ERROR) && v[3]) ? v[3] : 4);return;
    }
    if(!v[2]) {net.op=0;return;} /* WAIT needs a fresh tag, never replay its cached response. */
    if(net.op==UM_START || net.op==UM_POLL) {
        if(length!=10 || (v[3]!=1 && v[3]!=2) || v[4]!=3 || v[5]!=2) {fail(5);return;}
        net.seat=v[3]-1;memcpy(&net.seed,v+6,4);
        net.produced=net.accepted=3u;net.consumed=net.remote_until=0u;
        net.phase=MOLE_NET_FENCE;
    } else if(net.op==UM_BARRIER) {
        if(length!=3) {fail(5);return;}
        if(net.phase==MOLE_NET_ENDING)net.ready=1;else {net.phase=MOLE_NET_PLAY;net.dirty=1u;}
    } else if(net.op==UM_END) {
        if(length!=3) {fail(5);return;}net.phase=MOLE_NET_FINISHED;
    } else {fail(5);return;}
    net.sent_at=now();net.op=0;
}
void MoleNetPoll(void) {
    if(!net.phase || net.phase==MOLE_NET_ERROR) return;
    uint16_t time=now();
    if(net.phase==MOLE_NET_ENTER && net.op==3u) {
        um_flow(&net.serial,0);
        if((uint16_t)(time-net.sent_at)>=34u) {
            MoleUartSet57600();MoleUartFlush();net.op=0;
        }
        return;
    }
    um_flow(&net.serial,(uint8_t)(63u-UartUnreadCount()));um_poll(&net.serial,time,32);
    if(net.serial.phase==UM_FAULT) {fail(1);return;}
    uint8_t budget=64;
    while(budget-- && !IsUartRxBufferEmpty()) {
        int16_t b=UartReadChar();if(b<0) break;
        uint8_t n=um_byte(&net.serial,(uint8_t)b);if(n) accept(n);
        if(net.phase==MOLE_NET_ERROR) return;
    }
    um_flow(&net.serial,(uint8_t)(net.phase==MOLE_NET_ENTER && net.op==3u ? 0u : (63u-UartUnreadCount())));
    /* Matching may wait indefinitely. In play the module speaks at least once a
     * second, even while the other player is stalled, so silence means it died. */
    if((net.phase==MOLE_NET_PLAY || (net.serial.pending && net.phase!=MOLE_NET_MATCH)) &&
       (uint16_t)(time-net.sent_at)>5000u) {fail(3);return;}
    if(net.serial.pending) {
        if((uint16_t)(time-net.serial.since)>=250 && um_retry(&net.serial))net.serial.since=time;
        return;
    }
    if(net.serial.length || net.serial.phase!=UM_READY)return;
    if(net.phase==MOLE_NET_ENTER) {
        if(net.op==1u) {
            if(um_set_baud(&net.serial,net.request,57600UL)) {
                net.op=2u;net.sent_at=net.serial.since=time;
            }
            return;
        }
        if(net.op)return; /* the USART has not changed speed yet */
        uint8_t *p=net.request;
        p[2]=UM_START;memcpy(p+3,"MOLENET1",8);
        uint32_t compat=MOLE_VS_COMPAT;memcpy(p+11,&compat,4);memset(p+15,0,4);
        /* 0x80: packets repeat recent inputs, so a lost one rarely stalls play. */
        p[19]=1;p[20]=2;p[21]=0x80|UM_DEFER|2;p[22]=3;p[23]=0;p[24]=UM_START_OPT_INPUT_SLIM;
        if(request(UM_START,p+3,22))net.phase=MOLE_NET_MATCH;
    } else if(net.phase==MOLE_NET_MATCH)request(UM_POLL,0,0);
    else if(net.phase==MOLE_NET_FENCE) {uint8_t label=1;request(UM_BARRIER,&label,1);}
    else if(net.phase==MOLE_NET_ENDING){
        if(net.dirty){
            net.request[0]=UN_INPUT_SLIM_WRITE;
            net.request[1]=(uint8_t)net.consumed;net.request[2]=(uint8_t)net.accepted;
            if(um_datagram(&net.serial,net.request,2u)){net.dirty=0u;um_poll(&net.serial,time,32);}
        }else if(net.ready)request(UM_END,0,0);
        else {uint8_t label=2;request(UM_BARRIER,&label,1);}
    } else if(net.phase==MOLE_NET_PLAY) {
        if(net.dirty || (net.accepted<net.produced && (uint16_t)(time-net.upload_at)>=34u)) {
            uint8_t cnt=(uint8_t)(net.produced-net.accepted);
            if(cnt>8u)cnt=8u;
            net.request[0]=UN_INPUT_SLIM_WRITE;
            net.request[1]=(uint8_t)net.consumed;
            net.request[2]=(uint8_t)net.accepted;
            for(uint8_t i=0;i<cnt;i++) memcpy(net.request+3u+i*2u,&net.local_ring[(net.accepted+i)&7u],2);
            if(um_datagram(&net.serial,net.request,(uint8_t)(2u+cnt*2u))) {
                net.dirty=0u;net.upload_at=time;um_poll(&net.serial,time,32);
            }
        } else if(net.check_due) {
            net.request[0]=UN_CHECK_WRITE;
            memcpy(net.request+1,&net.check_frame,4);memcpy(net.request+5,&net.check_hash,4);
            if(um_datagram(&net.serial,net.request,8u)) {
                net.check_due=0u;um_poll(&net.serial,time,32);
            }
        }
    }
}
uint8_t MoleNetTake(uint16_t pads[2]) {
    if(net.phase!=MOLE_NET_PLAY || net.consumed>=net.remote_until || net.consumed>=net.accepted)return 0;
    uint8_t slot=(uint8_t)(net.consumed&7u);
    pads[net.seat]=net.local_ring[slot];
    pads[net.seat^1u]=net.remote_ring[slot];
    net.consumed++;net.preview_latched=0;net.dirty=1u;
    /* The fixed three-frame delay first returns three neutral grants. */
    if(net.preview_prefix)--net.preview_prefix;
    else if(net.preview_count){--net.preview_count;memmove(net.preview,net.preview+1,net.preview_count*2);}
    return 1;
}
void MoleNetSend(uint16_t pad) {
    if(net.phase!=MOLE_NET_PLAY || net.preview_latched)return;
    if(net.preview_count==4 || net.produced-net.consumed>=8u){fail(6);return;}
    net.local_ring[net.produced&7u]=pad;
    net.produced++;
    net.preview[net.preview_count++]=pad;
    net.preview_latched=1u;
    net.dirty=1u;
}
void MoleNetCheck(uint32_t frame,uint32_t hash) {
    if(net.phase!=MOLE_NET_PLAY)return;
    net.check_frame=frame;net.check_hash=hash;net.check_due=1u;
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
