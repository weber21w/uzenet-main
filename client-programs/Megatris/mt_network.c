/* Uzenet UART v4: pure binary PA7 entry (9600 -> UN_SET_BAUD 149148 cap 12),
 * cold-boot UM_LOW_ACK retry, UM_STATUS_TEXT v2, UM_DISPLAY_NAME, and
 * independent owner input transport. No AT commands are sent. */
#include <string.h>
#ifdef __AVR__
#include <avr/io.h>
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define memcpy_P memcpy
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

static u16 now(void) { return GetVsyncCounter(); }
static __attribute__((noinline)) u16 ms17(u16 t) { return (u16)(t*17u); }
static void fail_final(void) { um_flow(&net.serial,0); net.phase=MT_NET_ERROR; }
static __attribute__((noinline)) void fail_code(u8 code, u8 sub) {
    net.err_code=code; net.err_sub=sub;
    if(code>=3u && net.phase!=MT_NET_STATUS && net.serial.phase==UM_READY &&
       !net.serial.pending && !net.serial.length) {
        net.phase=MT_NET_STATUS; net.status_len=0; net.op=0; net.sent_at=now();
        return;
    }
    fail_final();
}
u8 um_write(u8 byte) { return (u8)(UartSendChar(byte)==0); }
static __attribute__((noinline)) void uart_init(u8 fast) {
#ifdef __AVR__
    UCSR0B=0; UCSR0A=_BV(U2X0);
    UBRR0H=fast?0:1; UBRR0L=fast?23:116; /* 149148 bps fast, 9600 bps entry */
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    InitUartRxBuffer(); InitUartTxBuffer();
    UCSR0B=_BV(RXEN0)|_BV(TXEN0);
#else
    (void)fast;
#endif
}
static void flow_update(void) { um_flow(&net.serial,(u8)(63u-UartUnreadCount())); }
static __attribute__((noinline)) u8 send_req(u8 op,u8 count) {
    if(net.serial.pending || net.serial.length) return 0;
    net.request[2]=op;
    if(!um_request(&net.serial,net.request,count)) return 0;
    u16 t=now();
    net.op=op; net.sent_at=t; net.serial.since=ms17(t);
    return 1;
}
static __attribute__((noinline)) void begin_entry(u16 t) {
    net.sent_at=t;
    um_reconnect(&net.serial,ms17(t),13u,2u);
}
static const u8 mtStartCfg[21] PROGMEM = {
    'M','E','G','A','T','R','0','1',
    (u8)(MT_NET_COMPAT),(u8)(MT_NET_COMPAT>>8),(u8)(MT_NET_COMPAT>>16),(u8)(MT_NET_COMPAT>>24),
    0,0,0,0,1,2,4,0,0
};
void MT_NetworkBegin(void) {
    u8 reuse=um_session_reusable;
    memset(&net,0,sizeof(net));
    uart_init(reuse);
    net.baud_state=reuse?2u:0u;
    net.phase=MT_NET_ENTER;
    begin_entry(now());
}
u8 MT_NetworkPhase(void) { return net.phase; }
u32 MT_NetworkSeed(void) { return net.seed; }
u8 MT_NetworkDrained(void) { return !net.tx_length; }
u8 MT_NetworkError(u8 *sub) { if(sub) *sub=net.err_sub; return net.err_code; }
const u8 *MT_NetworkStatusText(void) { return net.status_len?net.status_text:0; }
void MT_NetworkLoaded(void) {
    if(net.phase==MT_NET_ROOM) { net.phase=MT_NET_FENCE; net.ready=0; net.last_peer=net.fence_at=now(); }
}
void MT_NetworkRemote(MT_Netplay *play) {
    if(play->state || !play->rx_count) return;
    MT_NetplayRemote(play,net.rx);
    if(!play->state && play->rx_count) memmove(net.rx,net.rx+MT_NET_PACKET,play->rx_count*MT_NET_PACKET);
}
static __attribute__((noinline)) void accept(MT_Netplay *play,u8 length) {
    u8 *v=net.serial.rx.data;
    u8 op=net.op;
    if(net.phase==MT_NET_ENTER && net.baud_state==1u) {
        if(v[0]==UN_SET_BAUD_REPLY && length==6u) {
#ifdef __AVR__
            for(u8 w=0;w<2u;) { WaitVsync(1); if(IsUartTxBufferEmpty()) w++; }
#endif
            uart_init(1); net.baud_state=2u; net.sent_at=now();
        } else if(v[0]==UN_ERROR) fail_code(1u,(u8)(0xf0u|(v[2]&15u)));
        return;
    }
    u8 status=v[2];
    if(v[0]!=UM_REPLY || length<3u || (status&(UM_ERROR|UM_REPAIR))) {
        fail_code(4u,(length==4u && v[3])?v[3]:1u); return;
    }
    if(!(status&UM_OK)) {
        if(status) fail_code(4u,status);
        net.turn=(op==UM_INPUT_SEND); net.op=0; return;
    }
    if(op==UM_STATUS_TEXT) {
        if(length<7u || v[6]!=net.status_len) { fail_final(); return; }
        u8 total=v[5]>40u?40u:v[5];
        u8 chunk=(u8)(length-7u);
        for(u8 i=0;i<chunk && net.status_len<total;i++) net.status_text[net.status_len++]=v[7u+i];
        net.status_text[net.status_len]=0;
        net.op=0;
        if(!chunk || net.status_len>=total) fail_final();
        return;
    }
    if(op==UM_NAME_FORMAT) {
        if(length!=3u) goto bad2;
        net.baud_state=3u;
    } else if(op==UM_START || op==UM_POLL) {
        if(length!=10u || (v[3]!=1u && v[3]!=2u) || v[4]!=3u || v[5]!=4u) goto bad2;
        memcpy(&net.seed,v+6,4); net.ready=v[3];
    } else if(op==UM_DISPLAY_NAME) {
        if(length<5u || v[3]!=net.ready || v[4]>12u || length!=(u8)(5u+v[4])) goto bad2;
        u8 x=(net.ready?28u:2u);
        for(u8 i=0;i<12u;i++) PrintChar(x+i,27,i<v[4]?v[5u+i]:' ');
        ++net.ready; net.last_peer=now();
    } else if(op==UM_BARRIER) {
        if(length!=3u) goto bad2;
        net.phase=MT_NET_PLAY; net.last_peer=now();
    } else {
        if(op==UM_INPUT_SEND) {
            if(length!=3u && length!=11u) goto bad2;
            net.tx_frame++;
            if(net.tx[4] && (net.tx[0]&1u)) play->final_sent=1;
            net.tx_length=0;
            if(length==3u) goto done;
        } else if(op!=UM_INPUT_READ) goto bad2;
        if(length!=11u) goto bad2;
        u32 frame;
        memcpy(&frame,v+3,4);
        if(frame!=net.rx_frame || play->rx_count==MT_NET_RX_QUEUE) goto bad2;
        u8 *record=net.rx+play->rx_count*MT_NET_PACKET;
        record[0]=(u8)frame; record[1]=(u8)(frame>>8); memcpy(record+2,v+7,4);
        if(!MT_NetplayReceive(play,record,MT_NET_PACKET)) goto bad2;
        net.rx_frame++; net.last_peer=now();
    }
done:
    net.op=net.turn=0;
    return;
bad2:
    fail_code(2u,net.phase);
}

void MT_NetworkPoll(MT_Netplay *play) {
    u8 phase=net.phase;
    if(!phase || phase==MT_NET_ERROR) return;
    u16 time=now();
    u16 ms=ms17(time);
    if(phase==MT_NET_FENCE && (u16)(time-net.fence_at)>300u) { fail_code(3u,phase); return; }
    flow_update();
    um_poll(&net.serial,ms,32u);
    if(net.serial.phase==UM_FAULT) {
        if(phase==MT_NET_ENTER && net.last_phase==UM_LOW_ACK && net.entry_retries<5u) {
            net.entry_retries++; begin_entry(time); return;
        }
        fail_code(1u,(u8)((net.baud_state<<4)|(net.last_phase&15u)));
        return;
    }
    net.last_phase=net.serial.phase;
    for(u8 budget=64u;budget-- && !IsUartRxBufferEmpty();) {
        s16 byte=UartReadChar();
        u8 length=byte<0?0:um_byte(&net.serial,(u8)byte);
        if(length) { accept(play,length); if(net.phase==MT_NET_ERROR) return; }
    }
    flow_update();
    time=now(); ms=ms17(time); phase=net.phase;
    if(net.serial.pending) {
        if(phase!=MT_NET_MATCH && (u16)(time-net.sent_at)>600u) {
            fail_code(3u,(u8)((net.baud_state<<4)|(phase&15u))); return;
        }
        if((u16)(ms-net.serial.since)>=255u && um_retry(&net.serial)) net.serial.since=ms;
        return;
    }
    if(net.serial.length || net.serial.phase!=UM_READY) return;
    u8 *r=net.request;
    switch(phase) {
    case MT_NET_STATUS:
        if((u16)(time-net.sent_at)>20u) { fail_final(); return; }
        r[3]=20u; r[4]=2u; r[5]=UM_TXT_WAIT_OPPONENT; r[6]=net.status_len;
        send_req(UM_STATUS_TEXT,4u);
        break;
    case MT_NET_ENTER:
        if(!net.baud_state) {
            if(um_set_baud_cap(&net.serial,r,149148UL,12u)) {
                net.baud_state=1u; net.sent_at=time; net.serial.since=ms;
            }
        } else if(net.baud_state==2u) {
            r[3]=UM_NAME_UPPERCASE; r[4]=' ';
            send_req(UM_NAME_FORMAT,2u);
        } else if(net.baud_state==3u) {
            memcpy_P(r+3,mtStartCfg,21u);
            if(send_req(UM_START,21u)) net.phase=MT_NET_MATCH;
        }
        break;
    case MT_NET_MATCH:
        if(net.ready) {
            net.seat=(u8)(net.ready-1u);
            MT_NetplayInit(play,net.ready); net.phase=MT_NET_ROOM;
        } else send_req(UM_POLL,0);
        break;
    case MT_NET_FENCE:
        if(net.ready<2u) {
            if((u16)(time-net.last_peer)>=60u) { ++net.ready; net.last_peer=time; }
            else { r[3]=net.ready; r[4]=12u; send_req(UM_DISPLAY_NAME,2u); }
        } else { r[3]=1u; send_req(UM_BARRIER,1u); }
        break;
    case MT_NET_PLAY:
        if(play->state>=MT_NETPLAY_STATE_TIMED_OUT) { fail_code(4u,0); return; }
        if((u16)(time-net.last_peer)>300u) { fail_code(3u,phase); return; }
        if(!net.tx_length) net.tx_length=MT_NetplayFlush(play,net.tx);
        if(play->rx_count==MT_NET_RX_QUEUE) return;
        if(net.tx_length && !net.turn) {
            memcpy(r+3,&net.tx_frame,4);
            memcpy(r+7,net.tx+2,4);
            send_req(UM_INPUT_SEND,8u);
        } else if(time!=net.sent_at || net.turn) send_req(UM_INPUT_READ,0);
        break;
    }
}
void MT_NetworkWaitVsync(MT_Netplay *play,u8 frames) {
    u16 start=now();
    while((u16)(now()-start)<frames) MT_NetworkPoll(play);
}
void MT_NetworkClose(void) {
#ifdef __AVR__
    if(net.phase && net.baud_state>=2u && UM_CANCEL_KERNEL(&net.serial,63u)) {
        net.phase=MT_NET_OFF; return;
    }
#endif
    if(!net.phase) return;
    um_abort(&net.serial);
#ifdef __AVR__
    PORTD&=(u8)~_BV(PD3); DDRD|=_BV(PD3); WaitVsync(2); DDRD&=(u8)~_BV(PD3);
#endif
    uart_init(0); net.phase=MT_NET_OFF;
}
