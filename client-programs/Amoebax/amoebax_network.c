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
#include "amoebax_network.h"
#include "amoebax_netplay.h"
#include "amoebax_uart.h"
#include "un_minimal.h"
#include "un_cancel.h"
#include "data/amoebax_net_compat.h"

#define AX_NET_STATUS_COLS 20u
#define AX_NET_STATUS_ROWS 2u
#define AX_NET_STATUS_MAX  41u
#define AX_NET_FAST_UBRR   23u
#define AX_NET_FALL_UBRR   30u

enum { AX_NETWORK_FAIL_STATUS = AX_NETWORK_ERROR + 1 };

typedef struct {
    UnMinimal serial;
    AX_Netplay play;
    u8 request[25];
    u32 seed,tx_frame,rx_frame;
    u16 last_peer, sent_at, poll_at;
    u8 phase, op, error, ready;
    u8 turn, name_seat;
    u8 last_sphase, retries, baud_fb;
    u8 no_status, has_status, want_status;
    u8 st_off, st_hash, st_rev;
    char status_text[AX_NET_STATUS_MAX + 1u];
} AX_NetworkState;
static AX_NetworkState net;
static u8 net_saved_ubrr;

static u16 now(void) { return (u16)(GetVsyncCounter()*17u); }
static void fail_final(u8 err) {
    um_flow(&net.serial,0);
    net.error=err;
    net.phase=AX_NETWORK_ERROR;
    net.st_rev++;
}
static void fail(u8 err) {
    if(net.phase==AX_NETWORK_ERROR || net.phase==AX_NETWORK_FAIL_STATUS) return;
    if(net.serial.phase==UM_READY && !net.no_status &&
       (net.phase!=AX_NETWORK_ENTER || net.op==0u) &&
       !net.serial.pending && !net.serial.length) {
        net.error=err;
        net.op=0u;
        net.st_off=0u;
        net.has_status=0u;
        net.want_status=1u;
        net.phase=AX_NETWORK_FAIL_STATUS;
        net.sent_at=now();
        net.st_rev++;
        return;
    }
    fail_final(err);
}
u8 um_write(u8 byte) { return (u8)(UartSendChar(byte)==0); }
static u8 request(u8 op,const u8 *args,u8 count) {
    if(net.serial.pending || net.serial.length) return 0;
    net.request[2]=op;
    if(count) memcpy(net.request+3,args,count);
    if(!um_request(&net.serial,net.request,count)) return 0;
    net.op=op;net.sent_at=net.serial.since=now(); return 1;
}
static u8 start_baud(u8 fallback) {
    if(!um_set_baud_cap(&net.serial,net.request,
                        fallback ? AX_UART_FALLBACK_BAUD : AX_UART_FAST_BAUD,
                        fallback ? 0u : 12u)) return 0u;
    net.baud_fb=fallback;
    net.op=fallback ? 4u : 2u;
    net.sent_at=net.serial.since=now();
    return 1u;
}
void AX_NetworkBegin(void) {
    u8 ubrr=um_session_reusable ? net_saved_ubrr : 0u;
    memset(&net,0,sizeof(net));
    net.phase=AX_NETWORK_ENTER;
    net.sent_at=now();
    if(ubrr==AX_NET_FAST_UBRR || ubrr==AX_NET_FALL_UBRR){
        if(ubrr==AX_NET_FAST_UBRR) AX_UartSet149148();
        else AX_UartSet115200();
        net.baud_fb=(u8)(ubrr==AX_NET_FALL_UBRR);
        net.op=0u;
        um_reconnect(&net.serial,net.sent_at,13u,2u);
    }else{
        um_session_reusable=0u;
        AX_UartSet9600Idle();
        net.op=1u;
        um_start(&net.serial,net.sent_at,13u,2u);
    }
    net.last_sphase=net.serial.phase;
}
u8 AX_NetworkPhase(void) {
    return net.phase==AX_NETWORK_FAIL_STATUS ? AX_NETWORK_ERROR : net.phase;
}
u8 AX_NetworkError(void) { return net.error; }
u8 AX_NetworkWaiting(void) { return (u8)(net.play.stage_count==AX_NET_QUEUE); }
u32 AX_NetworkSeed(void) { return net.seed; }
const char *AX_NetworkStatusText(void) {
    return net.has_status ? net.status_text : (const char *)0;
}
u8 AX_NetworkStatusRev(void) { return net.st_rev; }
/* The gameplay receive packet is idle until the load barrier. Borrow it for
 * the two labels; the renderer draws them once before AX_NetworkLoaded(). */
const char *AX_NetworkName(u8 seat) { return (const char *)net.play.rx+seat*13u; }
void AX_NetworkLoaded(void) { net.phase=AX_NETWORK_FENCE; }

static void handle_status_text(u8 status,u8 length,const u8 *v) {
    if((status&UM_OK) && length>=7u && v[6]==net.st_off) {
        u8 total=v[5]>AX_NET_STATUS_MAX ? AX_NET_STATUS_MAX : v[5];
        u8 chunk=(u8)(length-7u);
        u8 off=net.st_off;
        for(u8 i=0u;i<chunk && off<total;i++) {
            u8 c=v[7u+i];
            if(c>='a' && c<='z') c=(u8)(c-('a'-'A'));
            net.status_text[off++]=(char)c;
        }
        net.status_text[off]=0;
        if(chunk && off<total) {
            net.st_off=off;
            net.want_status=1u;
            net.op=0u;
            return;
        }
        net.st_off=0u;
        net.want_status=0u;
        if(net.status_text[0]) {
            u8 h=1u;
            for(u8 i=0u;i<off;i++) h=(u8)((h<<1)^(u8)net.status_text[i]);
            if(!net.has_status || h!=net.st_hash) {
                net.has_status=1u;
                net.st_hash=h;
                net.st_rev++;
            }
        }
    } else {
        net.no_status=1u;
        net.st_off=0u;
        net.want_status=0u;
    }
    net.op=0u;
    if(net.phase==AX_NETWORK_FAIL_STATUS) fail_final(net.error);
}

static void accept(u8 length) {
    u8 *v=net.serial.rx.data, status=v[2];
    if(net.phase==AX_NETWORK_ENTER && (net.op==2u || net.op==4u)) {
        if(v[0]==UN_SET_BAUD_REPLY && length==6u) {
            net.op=3u;net.sent_at=now();um_flow(&net.serial,0);return;
        }
        if(v[0]==UN_ERROR && v[1]==UN_SET_BAUD && net.op==2u && start_baud(1u)) return;
        fail_final(2u);return;
    }
    if(v[0]!=UM_REPLY || length<3u) { fail(4u);return; }
    status=(u8)(status & (u8)~UM_OOB);
    if(net.op==UM_STATUS_TEXT) {
        handle_status_text(status,length,v);
        return;
    }
    if(status&(UM_ERROR|UM_REPAIR)) {
        fail((length>=4u && (status&UM_ERROR) && v[3]) ? v[3] : 4u);return;
    }
    if(!(status&UM_OK)) {
        if(status) { fail(5u);return; } /* Empty WAIT is polled with a new tag. */
        if(net.phase==AX_NETWORK_MATCH && !net.ready) {
            net.poll_at=now();
            if(!net.no_status) { net.st_off=0u;net.want_status=1u; }
        }
        net.turn=(u8)(net.op==UM_INPUT_SEND);net.op=0u;return;
    }
    if(net.op==UM_START || net.op==UM_POLL) {
        if(length!=10u || (v[3]!=1u && v[3]!=2u) || v[4]!=3u || v[5]!=4u) { fail(6u);return; }
        memcpy(&net.seed,v+6,4); net.ready=v[3]; net.last_peer=now();
        net.has_status=0u;net.want_status=0u;
        AX_NetplayInit(&net.play,(u8)(net.ready-1u),1u);
    } else if(net.op==UM_NAME_GET) {
        if(length<6u || v[3]!=net.name_seat || v[4]>24u || v[5]!=0u ||
           length!=(u8)(6u+(v[4]>12u?12u:v[4]))) { fail(6u);return; }
        memcpy(net.play.rx+net.name_seat*13u,v+6,length-6u);
        ++net.name_seat;net.last_peer=now();
    } else if(net.op==UM_BARRIER) {
        if(length!=3u) { fail(6u);return; }
        net.phase=AX_NETWORK_PLAY; net.last_peer=now();
    } else if(net.op==UM_INPUT_SEND) {
        if(length!=3u && length!=11u) { fail(6u);return; }
        net.tx_frame++;AX_NetplaySent(&net.play);
    } else if(net.op!=UM_INPUT_READ) { fail(6u);return; }
    if(net.op==UM_INPUT_READ || (net.op==UM_INPUT_SEND && length==11u)) {
        u32 frame;
        if(length!=11u) { fail(7u);return; }
        memcpy(&frame,v+3,4);
        if(frame!=net.rx_frame) { fail(7u);return; }
        v[5]=(u8)frame;v[6]=(u8)(frame>>8);
        if(!AX_NetplayReceive(&net.play,v+5,AX_NET_PACKET)) { fail(7u);return; }
        net.rx_frame++;net.last_peer=now();
    }
    net.op=net.turn=0u;
}

void AX_NetworkPoll(void) {
    if(!net.phase || net.phase==AX_NETWORK_ERROR) return;
    u16 time=now();
    if(net.phase==AX_NETWORK_ENTER && net.op==3u) {
        um_flow(&net.serial,0);
        if((u16)(time-net.sent_at)>=34u) {
            if(net.baud_fb) AX_UartSet115200();
            else AX_UartSet149148();
            AX_UartFlush();net.op=0u;
        }
        return;
    }
    um_flow(&net.serial,(u8)(63u-UartUnreadCount()));
    um_poll(&net.serial,time,32u);
    if(net.serial.phase==UM_FAULT) {
        if(net.phase==AX_NETWORK_ENTER && net.op==1u &&
           net.last_sphase==UM_LOW_ACK && net.retries<5u) {
            net.retries++;
            AX_UartSet9600Idle();
            um_start(&net.serial,time,13u,2u);
            net.last_sphase=net.serial.phase;
            return;
        }
        fail_final(1u);return;
    }
    net.last_sphase=net.serial.phase;
#ifdef __AVR__
    if(net.serial.phase>=UM_ENTRY && net.serial.phase<=UM_READY)
        UCSR0B=_BV(RXEN0)|_BV(TXEN0);
#endif
    u8 budget=64;
    while(budget-- && !IsUartRxBufferEmpty()) {
        s16 byte=UartReadChar();
        if(byte<0) break;
        u8 length=um_byte(&net.serial,(u8)byte);
        if(length) accept(length);
        if(net.phase==AX_NETWORK_ERROR) return;
    }
    um_flow(&net.serial,(u8)(net.phase==AX_NETWORK_ENTER && net.op==3u ? 0u : (63u-UartUnreadCount())));
    /* Reply processing may cross a VSync and refresh last_peer. */
    time=now();
    if(net.phase==AX_NETWORK_FAIL_STATUS && (u16)(time-net.sent_at)>=400u) {
        fail_final(net.error);return;
    }
    if(net.serial.pending) {
        u16 limit=(net.phase==AX_NETWORK_ENTER && (net.op==2u || net.op==4u)) ? 2000u : 5000u;
        if((u16)(time-net.sent_at)>limit) {
            if(net.phase==AX_NETWORK_ENTER) fail_final(2u);
            else fail(3u);
            return;
        }
        if((u16)(time-net.serial.since)>=250u && um_retry(&net.serial)) net.serial.since=time;
        return;
    }
    if(net.serial.length || net.serial.phase!=UM_READY) return;
    if(net.phase==AX_NETWORK_FAIL_STATUS) {
        if(net.want_status) {
            u8 args[4]={AX_NET_STATUS_COLS,AX_NET_STATUS_ROWS,
                        (u8)(UM_TXT_WAIT_OPPONENT|UM_TXT_PREFER_NAME),net.st_off};
            request(UM_STATUS_TEXT,args,4u);
        }
        return;
    }
    if(net.phase==AX_NETWORK_ENTER) {
        if(net.op==1u) {
            start_baud(0u);
            return;
        }
        if(net.op!=0u) return;
        u8 *p=net.request;
        p[2]=UM_START;memcpy(p+3,"AMOENET1",8);
        u32 compat=AX_NET_COMPAT;
        memcpy(p+11,&compat,4);memset(p+15,0,4);
        p[19]=1;p[20]=2;p[21]=4;p[22]=0;p[23]=0;
        if(um_request(&net.serial,net.request,21u)) {
            net.op=UM_START;net.sent_at=net.serial.since=time;net.phase=AX_NETWORK_MATCH;
        }
    } else if(net.phase==AX_NETWORK_MATCH) {
        if(net.ready) {
            /* Resolve display names before either console loads its well.
             * Unknown names are optional; never block a match indefinitely. */
            if(net.name_seat<2u) {
                if((u16)(time-net.last_peer)>=1000u) { ++net.name_seat;net.last_peer=time; }
                else { u8 args[3]={net.name_seat,0u,12u};request(UM_NAME_GET,args,3); }
                return;
            }
            net.phase=AX_NETWORK_ROOM;
        } else if(net.want_status && !net.no_status) {
            u8 args[4]={AX_NET_STATUS_COLS,AX_NET_STATUS_ROWS,
                        (u8)(UM_TXT_WAIT_OPPONENT|UM_TXT_PREFER_NAME),net.st_off};
            request(UM_STATUS_TEXT,args,4u);
        } else if((u16)(time-net.poll_at)>=100u) {
            request(UM_POLL,0,0);
        }
    } else if(net.phase==AX_NETWORK_FENCE) {
        u8 label=1;request(UM_BARRIER,&label,1);
    } else if(net.phase==AX_NETWORK_PLAY) {
        if(net.play.failed || (!net.play.remote_final && (u16)(time-net.last_peer)>5000u)) { fail(8u);return; }
        AX_NetplayFlush(&net.play,0);
        if(net.play.rx_count==AX_NET_RX_QUEUE) return;
        if(net.play.tx_length && !net.turn) {
            u8 args[8];memcpy(args,&net.tx_frame,4);memcpy(args+4,net.play.tx+2,4);
            request(UM_INPUT_SEND,args,sizeof args);
        } else if(time!=net.sent_at) request(UM_INPUT_READ,0,0);
    }
}
void AX_NetworkStep(AX_Match *m,u16 joy) {
    if(net.phase!=AX_NETWORK_PLAY) return;
    AX_NetplayRemote(&net.play,m); AX_NetplayRemote(&net.play,m);
    AX_NetplayLocal(&net.play,m,joy); AX_NetplayFlush(&net.play,m);
    AX_NetplayResult(&net.play,m); ++m->frame;
}
void AX_NetworkClose(void) {
    if(!net.phase) return;
    u8 baud_ready=(u8)(net.phase!=AX_NETWORK_ENTER || net.op==0u);
#ifdef __AVR__
    if(baud_ready && UM_CANCEL_KERNEL(&net.serial,63u)) {
        net_saved_ubrr=net.baud_fb ? AX_NET_FALL_UBRR : AX_NET_FAST_UBRR;
        net.phase=AX_NETWORK_OFF;
        return;
    }
#else
    (void)baud_ready;
#endif
    net_saved_ubrr=0u;
    um_abort(&net.serial);
#ifdef __AVR__
    PORTD&=(u8)~_BV(PD3);DDRD|=_BV(PD3);WaitVsync(2);DDRD&=(u8)~_BV(PD3);
#endif
    AX_UartSet9600();net.phase=AX_NETWORK_OFF;
}
