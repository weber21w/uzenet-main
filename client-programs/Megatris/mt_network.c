/* Uzenet UART v4: Columns' direct PA7 entry and independent input transport.
 * Independent owner input/garbage records use immediate input records.
 * Request storage remains owned by un_minimal through replies AND retries. */
#include <string.h>
#ifdef __AVR__
#include <avr/io.h>
#endif
#include "mt_network.h"
#include "un_minimal.h"
#include "un_cancel.h"
#include "data/mt_net_compat.h"

#if MEGATRIS_NET
#include "mt_storage.h"
#define net mtStorage.online.transport
#else
static MT_Network net;
#endif

/* Modular frame time avoids a discontinuity when the 16-bit VSync wraps. */
static u16 now(void) { return GetVsyncCounter(); }
static void fail(void) { um_flow(&net.serial,0); net.phase=MT_NET_ERROR; }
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
    um_reconnect(&net.serial,(u16)(now()*17u),13u,2u);
    net.request[2]=UM_START; memcpy(net.request+3,"MEGATR01",8);
    u32 compat=MT_NET_COMPAT;
    memcpy(net.request+11,&compat,4); memset(net.request+15,0,4);
    net.request[19]=1; net.request[20]=2; net.request[21]=4;
    net.request[22]=0; net.request[23]=0;
}
u8 MT_NetworkPhase(void) { return net.phase; }
u32 MT_NetworkSeed(void) { return net.seed; }
u8 MT_NetworkDrained(void) { return !net.tx_length; }
void MT_NetworkLoaded(void) {
    if(net.phase==MT_NET_ROOM) { net.phase=MT_NET_FENCE; net.ready=0; net.last_peer=net.fence_at=now(); }
}

void MT_NetworkRemote(MT_Netplay *play) {
    if(play->state || !play->rx_count) return;
    MT_NetplayRemote(play,net.rx);
    if(!play->state && play->rx_count) memmove(net.rx,net.rx+MT_NET_PACKET,play->rx_count*MT_NET_PACKET);
}
static void flush(MT_Netplay *play) {
    if(!net.tx_length) net.tx_length=MT_NetplayFlush(play,net.tx);
}
static void accept(MT_Netplay *play,u8 length) {
    u8 *v=net.serial.rx.data,status=v[2];
    if(v[0]!=UM_REPLY || length<3u || (status&(UM_ERROR|UM_REPAIR))) { fail();return; }
    if(!(status&UM_OK)) { if(status) fail(); net.turn=(net.op==UM_INPUT_SEND); net.op=0; return; }
    if(net.op==UM_START || net.op==UM_POLL) {
        if(length!=10u || (v[3]!=1u && v[3]!=2u) || v[4]!=3u || v[5]!=4u) { fail();return; }
        memcpy(&net.seed,v+6,4); net.ready=v[3];
    } else if(net.op==UM_NAME_GET) {
        if(length<6u || v[3]!=net.ready || v[4]>24u || v[5] ||
           length!=(u8)(6u+(v[4]>12u?12u:v[4]))) { fail();return; }
        /* The tilemap retains the name. Never keep a separate name buffer.
         * ready is now the name seat; its matchmaking value is no longer used. */
        for(u8 i=0;i<12u;i++) {
            u8 c=i<length-6u?v[6u+i]:' ';
            if(c>='a') c-='a'-'A';
            if(c<' ' || c>'Z') c=' ';
            PrintChar((net.ready?28:2)+i,27,c);
        }
        ++net.ready; net.last_peer=now();
    } else if(net.op==UM_BARRIER) {
        if(length!=3u) { fail();return; }
        net.phase=MT_NET_PLAY; net.last_peer=now();
    } else if(net.op==UM_INPUT_SEND) {
        if(length!=3u && length!=11u) { fail();return; }
        net.tx_frame++;
        if(net.tx[4] && (net.tx[0]&1u)) play->final_sent=1;
        net.tx_length=0;
    } else if(net.op!=UM_INPUT_READ) { fail();return; }
    if(net.op==UM_INPUT_READ || (net.op==UM_INPUT_SEND && length==11u)) {
        u32 frame;
        if(length!=11u) { fail();return; }
        memcpy(&frame,v+3,4);
        if(frame!=net.rx_frame) { fail();return; }
        u8 *record=net.rx+play->rx_count*MT_NET_PACKET;
        if(play->rx_count==MT_NET_RX_QUEUE) { fail();return; }
        record[0]=(u8)frame;record[1]=(u8)(frame>>8);memcpy(record+2,v+7,4);
        if(!MT_NetplayReceive(play,record,MT_NET_PACKET)) { fail();return; }
        net.rx_frame++;net.last_peer=now();
    }
    net.op=net.turn=0;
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
    /* Reply processing may cross a VSync and refresh last_peer. */
    time=now();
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
        /* Draw only after NetworkPrepare loaded the map. Missing names must
         * not prevent play; each optional lookup gets one second. */
        if(net.ready<2u) {
            if((u16)(time-net.last_peer)>=60u) { ++net.ready;net.last_peer=time; }
            else { u8 args[3]={net.ready,0,12};request(UM_NAME_GET,args,3); }
        } else { u8 label=1; request(UM_BARRIER,&label,1); }
    } else if(net.phase==MT_NET_PLAY) {
        if(play->state>=MT_NETPLAY_STATE_TIMED_OUT || (u16)(time-net.last_peer)>300u) { fail();return; }
        flush(play);
        if(play->rx_count==MT_NET_RX_QUEUE) return;
        if(net.tx_length && !net.turn) {
            u8 args[8];memcpy(args,&net.tx_frame,4);memcpy(args+4,net.tx+2,4);
            request(UM_INPUT_SEND,args,sizeof args);
        } else if(time!=net.sent_at) request(UM_INPUT_READ,0,0);
    }
}
void MT_NetworkWaitVsync(MT_Netplay *play,u8 frames) {
    u16 start=now();
    while((u16)(now()-start)<frames) MT_NetworkPoll(play);
}
void MT_NetworkClose(void) {
#ifdef __AVR__
    if(net.phase && UM_CANCEL_KERNEL(&net.serial,63u)){uart_init();net.phase=MT_NET_OFF;return;}
#endif
    if(!net.phase) return;
    um_abort(&net.serial);
#ifdef __AVR__
    PORTD&=(u8)~_BV(PD3); DDRD|=_BV(PD3); WaitVsync(2); DDRD&=(u8)~_BV(PD3);
#endif
    uart_init(); net.phase=MT_NET_OFF;
}
