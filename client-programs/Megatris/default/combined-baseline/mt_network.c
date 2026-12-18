/* Uzenet UART v4: Columns' direct PA7 entry and reliable CHAT service.
 * The game retains deterministic delayed lockstep, with batches of inputs.
 * Request storage remains owned by un_minimal through replies AND retries. */
#include <string.h>
#ifdef __AVR__
#include <avr/io.h>
#endif
#include "mt_network.h"
#include "un_minimal.h"
#include "data/mt_net_compat.h"

typedef struct {
    UnMinimal serial;
    u8 request[25], tx[MT_NET_PACKET], rx[MT_NET_PACKET];
    u32 seed;
    u16 last_peer, sent_at, last_send, fence_at;
    u8 phase, op, upload, uploaded, tx_length;
    u8 read_used, read_total, need_next, ready, seat, turn;
} MT_Network;
static MT_Network net;

/* Modular frame time avoids a discontinuity when the 16-bit VSync wraps. */
static u16 now(void) { return GetVsyncCounter(); }
static void fail(void) { um_abort(&net.serial); net.phase=MT_NET_ERROR; }
u8 um_write(u8 byte) { return (u8)(UartSendChar(byte)==0); }
static void uart_init(void) {
#ifdef __AVR__
    UCSR0B=0;
    UCSR0A=_BV(U2X0);
    UBRR0H=0; UBRR0L=30;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    InitUartRxBuffer(); InitUartTxBuffer();
    UCSR0B=_BV(RXEN0)|_BV(TXEN0);
#endif
}
static u8 request(u8 op,const u8 *args,u8 count) {
    if(net.serial.pending || net.serial.length) return 0;
    net.request[2]=op;
    if(count) memcpy(net.request+3,args,count);
    if(!um_request(&net.serial,net.request,count)) return 0;
    net.op=op; net.sent_at=now(); net.serial.since=(u16)(now()*17u);
    return 1;
}
void MT_NetworkBegin(void) {
    memset(&net,0,sizeof(net)); uart_init();
    net.phase=MT_NET_ENTER; net.sent_at=now();
    um_start(&net.serial,(u16)(now()*17u),13u,2u);
    net.request[2]=UM_START; memcpy(net.request+3,"MEGATR01",8);
    u32 compat=MT_NET_COMPAT;
    memcpy(net.request+11,&compat,4); memset(net.request+15,0,4);
    net.request[19]=1; net.request[20]=2; net.request[21]=1;
    net.request[22]=0; net.request[23]=0;
}
u8 MT_NetworkPhase(void) { return net.phase; }
u32 MT_NetworkSeed(void) { return net.seed; }
u8 MT_NetworkDrained(void) { return !net.tx_length && !net.upload; }
void MT_NetworkLoaded(void) {
    if(net.phase==MT_NET_ROOM) { net.phase=MT_NET_FENCE; net.fence_at=now(); }
}

static u16 get16(const u8 *p) { return (u16)p[0]|((u16)p[1]<<8); }
static void put16(u8 *p,u16 v) { p[0]=(u8)v; p[1]=(u8)(v>>8); }
static u8 receive(MT_Netplay *play) {
    u8 count=net.rx[2]&0x7fu;
    if(count>MT_NET_BATCH || net.read_total!=7u+2u*count) return 0;
    u16 first=get16(net.rx);
    for(u8 i=0;i<count;i++) {
        u16 frame=(u16)(first+i);
        /* A repeated reliable batch is harmless; conflicts still fail. */
        if((s16)(frame-play->simulation_frame)<0) continue;
        if(!MT_NetplayInjectRemoteInput(play,frame,get16(net.rx+7u+2u*i))) return 0;
    }
    if(net.rx[2]&0x80u) MT_NetplayInjectRemoteHash(play,get16(net.rx+3),get16(net.rx+5));
    return play->state!=MT_NETPLAY_STATE_DESYNC;
}
static void flush(MT_Netplay *play) {
    if(net.tx_length) return;
    u16 frame,buttons,first=0;
    u8 count=0;
    while(count<MT_NET_BATCH && MT_NetplayGetNextLocalInput(play,&frame,&buttons)) {
        if(count && frame!=(u16)(first+count)) break;
        if(!count) first=frame;
        put16(net.tx+7u+2u*count,buttons);
        MT_NetplayMarkLocalInputSent(play,frame); count++;
    }
    if(!count && !play->pending_hash_valid && (u16)(now()-net.last_send)<60u) return;
    put16(net.tx,first); net.tx[2]=count;
    put16(net.tx+3,0); put16(net.tx+5,0);
    if(play->pending_hash_valid) {
        net.tx[2]|=0x80u;
        put16(net.tx+3,play->pending_hash_frame); put16(net.tx+5,play->pending_hash_value);
        play->pending_hash_valid=0;
    }
    net.tx_length=(u8)(7u+2u*count); net.last_send=now();
}
static void accept(MT_Netplay *play,u8 length) {
    u8 *v=net.serial.rx.data,status=v[2];
    if(v[0]!=UM_REPLY || length<3u || (status&(UM_ERROR|UM_REPAIR))) { fail();return; }
    if(!(status&UM_OK)) { if(status) fail(); net.op=0; return; }
    if(net.op==UM_START || net.op==UM_POLL) {
        if(length!=10u || (v[3]!=1u && v[3]!=2u) || v[4]!=3u || v[5]!=1u) { fail();return; }
        memcpy(&net.seed,v+6,4); net.ready=v[3];
    } else if(net.op==UM_BARRIER) {
        if(length!=3u) { fail();return; }
        net.phase=MT_NET_PLAY; net.last_peer=now();
    } else if(net.op==UM_CHAT_BEGIN) {
        if(length!=3u) { fail();return; }
        net.upload=1; net.uploaded=0;
    } else if(net.op==UM_CHAT_WRITE) {
        if(length!=3u) { fail();return; }
        u8 count=(u8)(net.tx_length-net.uploaded);
        net.uploaded+=(count>18u?18u:count);
        if(net.uploaded==net.tx_length) net.upload=2;
    } else if(net.op==UM_CHAT_STATUS) {
        if(length!=4u || v[3]>2u) { fail();return; }
        if(net.upload==2u && !v[3]) { net.tx_length=0; net.upload=0; }
    } else if(net.op==UM_CHAT_READ || net.op==UM_CHAT_NEXT) {
        if(length!=3u) {
            if(length<9u || v[3]!=(1u<<(net.seat^1u)) || v[4]!=(1u<<net.seat) ||
               v[5]!=MT_NET_CHANNEL || v[6]<7u || v[6]>MT_NET_PACKET || v[7]!=net.read_used ||
               (net.read_used && v[6]!=net.read_total) || net.read_used+length-8u>v[6]) { fail();return; }
            net.read_total=v[6]; memcpy(net.rx+net.read_used,v+8,length-8u);
            net.read_used+=(u8)(length-8u); net.need_next=1;
            if(net.read_used==net.read_total) {
                if(!receive(play)) { fail();return; }
                net.last_peer=now();
            }
        } else {
            if(net.op==UM_CHAT_NEXT && net.read_used!=net.read_total) { fail();return; }
            net.read_used=net.read_total=net.need_next=0;
        }
    } else { fail();return; }
    net.op=0;
}
void MT_NetworkPoll(MT_Netplay *play) {
    if(!net.phase || net.phase==MT_NET_ERROR) return;
    u16 time=now();
    if(net.phase==MT_NET_FENCE && (u16)(time-net.fence_at)>300u) { fail();return; }
    um_flow(&net.serial,(u8)(63u-UartUnreadCount()));
    um_poll(&net.serial,(u16)(time*17u),32u);
    if(net.serial.phase==UM_FAULT) { fail();return; }
    u8 budget=64;
    while(budget-- && !IsUartRxBufferEmpty()) {
        s16 byte=UartReadChar(); if(byte<0) break;
        u8 length=um_byte(&net.serial,(u8)byte);
        if(length) accept(play,length);
        if(net.phase==MT_NET_ERROR) return;
    }
    um_flow(&net.serial,(u8)(63u-UartUnreadCount()));
    if(net.serial.pending) {
        if((u16)(time-net.sent_at)>300u) { fail();return; }
        if((u16)((u16)(time*17u)-net.serial.since)>=255u && um_retry(&net.serial))
            net.serial.since=(u16)(time*17u);
        return;
    }
    if(net.serial.length || net.serial.phase!=UM_READY) return;
    if(net.phase==MT_NET_ENTER) {
        if(um_request(&net.serial,net.request,21u)) {
            net.op=UM_START; net.sent_at=time; net.serial.since=(u16)(time*17u); net.phase=MT_NET_MATCH;
        }
    } else if(net.phase==MT_NET_MATCH) {
        if(net.ready) {
            net.seat=(u8)(net.ready-1u);
            MT_NetplayInit(play,net.ready); net.phase=MT_NET_ROOM;
        } else request(UM_POLL,0,0);
    } else if(net.phase==MT_NET_FENCE) {
        u8 label=1; request(UM_BARRIER,&label,1);
    } else if(net.phase==MT_NET_PLAY) {
        if(play->state>=MT_NETPLAY_STATE_TIMED_OUT || (u16)(time-net.last_peer)>300u) { fail();return; }
        if(net.need_next) { request(UM_CHAT_NEXT,0,0);return; }
        flush(play);
        net.turn^=1u;
        if(net.turn) { request(UM_CHAT_READ,0,0);return; }
        if(net.upload==1u) {
            u8 count=(u8)(net.tx_length-net.uploaded);
            request(UM_CHAT_WRITE,net.tx+net.uploaded,count>18u?18u:count);
        } else if(!net.upload && net.tx_length) {
            u8 args[3]={(u8)(1u<<(net.seat^1u)),MT_NET_CHANNEL,net.tx_length};
            request(UM_CHAT_BEGIN,args,3);
        } else request(UM_CHAT_STATUS,0,0);
    }
}
void MT_NetworkWaitVsync(MT_Netplay *play,u8 frames) {
    u16 start=now();
    while((u16)(now()-start)<frames) MT_NetworkPoll(play);
}
void MT_NetworkClose(void) {
    if(!net.phase) return;
    um_abort(&net.serial);
#ifdef __AVR__
    PORTD&=(u8)~_BV(PD3); DDRD|=_BV(PD3); WaitVsync(2); DDRD&=(u8)~_BV(PD3);
#endif
    uart_init(); net.phase=MT_NET_OFF;
}
