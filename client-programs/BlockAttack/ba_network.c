/* Uzenet UART v4: direct PA7 entry and independent input streaming.
 * Each player advances independently and replays the other owner's records.
 * Request storage remains owned by un_minimal through replies AND retries. */
#include <string.h>
#ifdef __AVR__
#include <avr/io.h>
#endif
#include "ba_network.h"
#include "un_minimal.h"
#include "un_cancel.h"
#include "data/ba_net_compat.h"

typedef struct {
    UnMinimal serial;
    u8 request[25], tx[BA_NET_PACKET], rx[BA_NET_PACKET];
    u32 seed, tx_frame, rx_frame;
    u16 last_peer, sent_at, fence_at;
    u8 phase, op, tx_length, ready, seat, turn;
} BA_Network;
static BA_Network net;

/* Modular frame time avoids a discontinuity when the 16-bit VSync wraps. */
static u16 now(void) { return GetVsyncCounter(); }
static void fail(void) { um_flow(&net.serial,0); net.phase=BA_NET_ERROR; }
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
void BA_NetworkBegin(void) {
    memset(&net,0,sizeof(net)); uart_init();
    net.phase=BA_NET_ENTER; net.sent_at=now();
    um_reconnect(&net.serial,(u16)(now()*17u),13u,2u);
    net.request[2]=UM_START; memcpy(net.request+3,"BLKATK01",8);
    u32 compat=BA_NET_COMPAT;
    memcpy(net.request+11,&compat,4); memset(net.request+15,0,4);
    net.request[19]=1; net.request[20]=2; net.request[21]=3;
    net.request[22]=0; net.request[23]=0;
}
u8 BA_NetworkPhase(void) { return net.phase; }
u32 BA_NetworkSeed(void) { return net.seed; }
void BA_NetworkLoaded(void) {
    if(net.phase==BA_NET_ROOM) { net.phase=BA_NET_FENCE; net.fence_at=now(); }
}

static void accept(BA_Async *play,u8 length) {
    u8 *v=net.serial.rx.data,status=v[2];
    if(v[0]!=UM_REPLY || length<3u || (status&(UM_ERROR|UM_REPAIR))) { fail();return; }
    if(!(status&UM_OK)) { if(status) fail(); net.turn=(net.op==UM_INPUT_SEND); net.op=0; return; }
    if(net.op==UM_START || net.op==UM_POLL) {
        if(length!=10u || (v[3]!=1u && v[3]!=2u) || v[4]!=3u || v[5]!=3u) { fail();return; }
        memcpy(&net.seed,v+6,4); net.ready=v[3];
    } else if(net.op==UM_BARRIER) {
        if(length!=3u) { fail();return; }
        net.phase=BA_NET_PLAY; net.last_peer=now();
    } else if(net.op==UM_INPUT_SEND) {
        if(length!=3u && length!=10u) { fail();return; }
        net.tx_frame++; net.tx_length=0;
    } else if(net.op!=UM_INPUT_READ) { fail();return; }
    if(net.op==UM_INPUT_READ || (net.op==UM_INPUT_SEND && length==10u)) {
        u32 frame;
        if(length!=10u) { fail();return; }
        memcpy(&frame,v+3,4);
        if(frame!=net.rx_frame) { fail();return; }
        net.rx[0]=(u8)frame;net.rx[1]=(u8)(frame>>8);memcpy(net.rx+2,v+7,3);
        if(!BA_AsyncReceive(play,net.rx,BA_NET_PACKET)) { fail();return; }
        net.rx_frame++; net.last_peer=now();
    }
    net.op=net.turn=0;
}
void BA_NetworkPoll(BA_Async *play) {
    if(!net.phase || net.phase==BA_NET_ERROR) return;
    u16 time=now();
    if(net.phase==BA_NET_FENCE && (u16)(time-net.fence_at)>300u) { fail();return; }
    um_flow(&net.serial,(u8)(63u-UartUnreadCount()));
    um_poll(&net.serial,(u16)(time*17u),32u);
    if(net.serial.phase==UM_FAULT) { fail();return; }
    u8 budget=64;
    while(budget-- && !IsUartRxBufferEmpty()) {
        s16 byte=UartReadChar(); if(byte<0) break;
        u8 length=um_byte(&net.serial,(u8)byte);
        if(length) accept(play,length);
        if(net.phase==BA_NET_ERROR) return;
    }
    um_flow(&net.serial,(u8)(63u-UartUnreadCount()));
    time=now();
    if(net.serial.pending) {
        if((u16)(time-net.sent_at)>300u) { fail();return; }
        if((u16)((u16)(time*17u)-net.serial.since)>=255u && um_retry(&net.serial))
            net.serial.since=(u16)(time*17u);
        return;
    }
    if(net.serial.length || net.serial.phase!=UM_READY) return;
    if(net.phase==BA_NET_ENTER) {
        if(um_request(&net.serial,net.request,21u)) {
            net.op=UM_START; net.sent_at=time; net.serial.since=(u16)(time*17u); net.phase=BA_NET_MATCH;
        }
    } else if(net.phase==BA_NET_MATCH) {
        if(net.ready) {
            net.seat=(u8)(net.ready-1u);
            BA_AsyncInit(play,net.ready); net.phase=BA_NET_ROOM;
        } else request(UM_POLL,0,0);
    } else if(net.phase==BA_NET_FENCE) {
        u8 label=1; request(UM_BARRIER,&label,1);
    } else if(net.phase==BA_NET_PLAY) {
        if(play->failed || (play->done!=3u && (u16)(time-net.last_peer)>300u)) { fail();return; }
        if(!net.tx_length) net.tx_length=BA_AsyncFlush(play,net.tx);
        if(net.tx_length && !net.turn && (u16)(play->received-play->played)<BA_ASYNC_REMOTE) {
            u8 args[7];memcpy(args,&net.tx_frame,4);memcpy(args+4,net.tx+2,3);
            request(UM_INPUT_SEND,args,sizeof(args));
        } else if((u16)(play->received-play->played)<BA_ASYNC_REMOTE && time!=net.sent_at) request(UM_INPUT_READ,0,0);

    }
}
void BA_NetworkWaitVsync(BA_Async *play,u8 frames) {
    u16 start=now();
    while((u16)(now()-start)<frames) BA_NetworkPoll(play);
}
void BA_NetworkClose(void) {
    if(!net.phase) return;
#ifdef __AVR__
    if(UM_CANCEL_KERNEL(&net.serial,63u)){uart_init();net.phase=BA_NET_OFF;return;}
#endif
    um_abort(&net.serial);
#ifdef __AVR__
    UCSR0B=0;
    PORTD&=(u8)~_BV(PD3); DDRD|=_BV(PD3); WaitVsync(2); PORTD|=_BV(PD3);
#endif
    uart_init(); net.phase=BA_NET_OFF;
}
