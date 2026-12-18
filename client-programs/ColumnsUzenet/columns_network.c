/* UART v4 controlled client. Independent input records carry game events; the
 * lockstep EXCHANGE, prediction, and REPLAY commands are never used. */
#include <string.h>
#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#else
#define PSTR(s) (s)
#define pgm_read_byte(p) (*(const u8 *)(p))
#endif
#include "columns_network.h"
#include "columns_netplay.h"
#include "columns_uart.h"
#include "un_minimal.h"
#include "un_cancel.h"
#include "data/columns_net_compat.h"

typedef struct {
    UnMinimal serial;
    ColumnsNetplay play;
    u8 request[22], rx[CN_PACKET];
    u32 seed, tx_frame, rx_frame;
    u16 last_peer, sent_at;
    u8 phase, op, ready;
    u8 turn;
} ColumnsNetworkState;
static ColumnsNetworkState net;
static u16 now(void) { return (u16)(GetVsyncCounter()*17u); }
static void fail(void) { um_flow(&net.serial,0);net.phase=CN_ERROR; }
u8 um_write(u8 byte) { return (u8)(UartSendChar(byte)==0); }
static u8 request(u8 op,const u8 *args,u8 count) {
    if(net.serial.pending || net.serial.length) return 0;
    if(op==UM_INPUT_SEND || op==UM_INPUT_READ) {
        u8 space=(u8)(CN_QUEUE-(u16)(net.play.received-net.play.tick));
        if(!space)return 0;
        net.request[2]=UM_BURST;net.request[3]=UM_BURST_INPUT;
        net.request[4]=space>8u?8u:space;net.request[5]=16u;
        if(count)memcpy(net.request+6,args,count);
        count+=3;
    }else{
        net.request[2]=op;
        if(count) memcpy(net.request+3,args,count);
    }
    if(!um_request(&net.serial,net.request,count)) return 0;
    net.op=op;net.sent_at=net.serial.since=now(); return 1;
}
void ColumnsNetworkBegin(void) {
    memset(&net,0,sizeof(net));
    ColumnsUartSet115200();
    net.phase=CN_ENTER;
    net.sent_at=now();
    um_reconnect(&net.serial,now(),13u,2u);
    /* Startup borrows the unused remote queue, retained through response AND TX. */
    u8 *p=(u8*)net.play.remote;
    p[2]=UM_START;memcpy(p+3,"COLUNET1",8);
    u32 compat=COLUMNS_NET_COMPAT;
    memcpy(p+11,&compat,4);memset(p+15,0,4);
    p[19]=1;p[20]=2;p[21]=2;p[22]=0;p[23]=0;
}
u8 ColumnsNetworkPhase(void) { return net.phase; }
u8 ColumnsNetworkSeat(void) { return net.play.seat; }
u32 ColumnsNetworkSeed(void) { return net.seed; }
void ColumnsNetworkLoaded(void) { net.phase=CN_FENCE; }
static void accept(u8 length) {
    u8 *v=net.serial.rx.data, status=v[2];
    if(v[0]!=UM_REPLY || length<3u || (status&(UM_ERROR|UM_REPAIR))) { fail();return; }
    if(!(status&UM_OK)) {
        if(status) fail(); /* Empty WAIT is polled with a new tag. */
        net.turn=(net.op==UM_INPUT_SEND);net.op=0;return;
    }
    if(net.op==UM_START || net.op==UM_POLL) {
        if(length!=10u || (v[3]!=1u && v[3]!=2u) || v[4]!=3u || v[5]!=2u) { fail();return; }
        memcpy(&net.seed,v+6,4); net.ready=v[3];
    } else if(net.op==UM_BARRIER) {
        if(length!=3u) { fail();return; }
        net.phase=CN_PLAY; net.last_peer=now();
    } else if(net.op==UM_INPUT_SEND) {
        if(length!=3u && length<10u) { fail();return; }
        net.tx_frame++;net.play.tx_length=0;
    } else if(net.op!=UM_INPUT_READ) { fail();return; }
    if(net.op==UM_INPUT_READ || (net.op==UM_INPUT_SEND && length!=3u)) {
        u32 frame;
        if(length<10u || !v[7] || v[7]>8u || length!=8u+2u*v[7] ||
           v[7]>CN_QUEUE-(u16)(net.play.received-net.play.tick)) { fail();return; }
        memcpy(&frame,v+3,4);
        if(frame!=net.rx_frame) { fail();return; }
        for(u8 i=0;i<v[7];i++){
            net.rx[0]=(u8)frame;net.rx[1]=(u8)(frame>>8);memcpy(net.rx+2,v+8+2u*i,2);
            if(!CN_Receive(&net.play,net.rx,CN_PACKET)) { fail();return; }
            net.rx_frame++;frame++;
        }
        net.last_peer=now();
    }
    net.op=net.turn=0;
}

void ColumnsNetworkPoll(void) {
    if(!net.phase || net.phase==CN_ERROR) return;
    u16 time=now();
    um_flow(&net.serial,(u8)(63u-UartUnreadCount()));
    um_poll(&net.serial,time,32u);
    if(net.serial.phase==UM_FAULT) { fail();return; }
    u8 budget=64;
    while(budget-- && !IsUartRxBufferEmpty()) {
        s16 byte=UartReadChar();
        if(byte<0) break;
        u8 length=um_byte(&net.serial,(u8)byte);
        if(length) accept(length);
        if(net.phase==CN_ERROR) return;
    }
    um_flow(&net.serial,(u8)(63u-UartUnreadCount()));
    /* Reply processing may cross a VSync and refresh last_peer. */
    time=now();
    if(net.serial.pending) {
        if((u16)(time-net.sent_at)>5000u) { fail();return; }
        if((u16)(time-net.serial.since)>=250u && um_retry(&net.serial)) net.serial.since=time;
        return;
    }
    if(net.serial.length || net.serial.phase!=UM_READY) return;
    if(net.phase==CN_ENTER) {
        if(um_request(&net.serial,(u8*)net.play.remote,21u)) {
            net.op=UM_START;net.sent_at=net.serial.since=time;net.phase=CN_MATCH;
        }
    } else if(net.phase==CN_MATCH) {
        if(net.ready) {
            u8 seat=(u8)(net.ready-1u);
            CN_Init(&net.play,seat);net.phase=CN_ROOM;
        } else request(UM_POLL,0,0);
    } else if(net.phase==CN_FENCE) {
        u8 label=1;request(UM_BARRIER,&label,1);
    } else if(net.phase==CN_PLAY) {
        if(net.play.failed || ((u16)(time-net.last_peer)>5000u)) { fail();return; }
        CN_Flush(&net.play);
        if((u16)(net.play.received-net.play.tick)>=CN_QUEUE) return;
        if(net.play.tx_length && !net.turn) {
            u8 args[6];memcpy(args,&net.tx_frame,4);memcpy(args+4,net.play.tx+2,2);
            request(UM_INPUT_SEND,args,sizeof args);
        } else if(time!=net.sent_at) request(UM_INPUT_READ,0,0);
    }
}
u8 ColumnsNetworkLocal(u16 record,u16 *accepted) {
    if(net.phase!=CN_PLAY) return 0;
    if(!(record&CN_FINAL)) record|=CN_Effects(&net.play);
    if(!CN_Capture(&net.play,record) || !CN_Accept(&net.play,net.play.seat,record)) { fail();return 0; }
    CN_Flush(&net.play);*accepted=record;return 1;
}
u8 ColumnsNetworkRemote(u16 *record) {
    if(!CN_Remote(&net.play,record)) return 0;
    if(!CN_Accept(&net.play,net.play.seat^1u,*record)) { fail();return 0; }
    return 1;
}
void ColumnsNetworkOffer(u8 source,u8 garbage,u8 curse) {
    CN_Offer(&net.play,source,garbage,curse);
}
void ColumnsWaitVsync(u8 frames) {
    u16 start=GetVsyncCounter();
    while((u16)(GetVsyncCounter()-start)<frames) ColumnsNetworkPoll();
}
void ColumnsNetworkClose(void) {
#ifdef __AVR__
    if(net.phase && UM_CANCEL_KERNEL(&net.serial,63u)){ColumnsUartSet115200();net.phase=CN_OFF;return;}
#endif
    if(!net.phase) return;
    um_abort(&net.serial);
#ifdef __AVR__
    PORTD&=(u8)~_BV(PD3);DDRD|=_BV(PD3);WaitVsync(2);DDRD&=(u8)~_BV(PD3);
#endif
    ColumnsUartSet115200();net.phase=CN_OFF;
}
