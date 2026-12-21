/* UART v4 fixed-room adapter and drop-in bootstrap. Lockstep only; frozen
 * admission is in kitty_drop.c/kitty_snapshot.h. Saved Wi-Fi is unchanged. */
#include <string.h>
#include <uzebox.h>
#include <avr/pgmspace.h>
#ifdef __AVR__
#include <avr/io.h>
#endif
#include "kitty_network.h"
#include "un_pad.h"
#include "kitty_transport.h"
#include "data/net_compat.h"
#ifndef UART_RX_BUFFER_SIZE
#define UART_RX_BUFFER_SIZE 32
#endif

KittyTransport kittyTransport;
uint8_t kittyTransportMode;
#define net kittyTransport.online
static uint16_t now(void) { return (uint16_t)(GetVsyncCounter()*17u); }
static void statusRaster(uint8_t compact) {
#ifdef __AVR__
    /* The one-time status reply can escape beyond the 31-byte RX ring.
     * Keep a short connection-screen raster while foreground drains it.
     * Steady gameplay retains the full 208-line display and existing rings. */
    SetRenderingParameters(FIRST_RENDER_LINE,compact?8:SCREEN_TILES_V*8);
#else
    (void)compact;
#endif
}
static void fail(void) {
    if(!net.error) net.error=net.boot?net.boot:(net.serial.phase==UM_FAULT?9:10);
    if(net.pad.phase==UMP_ROOM && net.ready==1) statusRaster(0);
    um_abort(&net.serial); net.pad.phase=UMP_FAILED; net.boot=0;
}
uint8_t um_write(uint8_t b) { return UartSendChar(b)==0; }
static void baud(uint16_t divider) {
#ifdef __AVR__
    UCSR0B=0; UCSR0A=_BV(U2X0);
    UBRR0H=divider>>8; UBRR0L=divider;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    UCSR0B=_BV(RXEN0)|_BV(TXEN0);
#else
    (void)divider;
#endif
    InitUartRxBuffer(); InitUartTxBuffer();
}
static uint8_t tx_idle(void) {
#ifdef __AVR__
    return IsUartTxBufferEmpty() && (UCSR0A&_BV(TXC0));
#else
    return IsUartTxBufferEmpty();
#endif
}
void kn_begin(uint8_t setup[25],uint8_t local,uint8_t total) {
    uint8_t dropin=!total;
    if(dropin) total=4;
    kittyTransportMode=KT_ONLINE;
    memset(&net,0,sizeof(net)); memset(setup,0,25);
    /* The caller lends unused enemy storage through ROOM and TX completion. */
    setup[2]=UM_START;
    memcpy_P(setup+3,PSTR("KITTYBR1"),8);
    uint32_t compat=KITTY_NET_COMPAT;
    for(uint8_t i=0;i<4;i++) setup[11+i]=(uint8_t)(compat>>(i*8));
    setup[19]=dropin?1:local; setup[20]=total; setup[21]=dropin?0x11:1; setup[22]=dropin?2:UM_AUTO_DELAY|4;
    net.serial.tx=setup; net.pad.phase=UMP_ENTER; net.pad.local_bytes=dropin?local:0;
    if((local!=1 && local!=2) || (total!=2 && total!=4) || local>total) { fail(); return; }
    net.boot=1; net.stage_at=net.last_reply=now();
#ifdef __AVR__
    DDRD&=(uint8_t)~_BV(PD3);
    EmulatorHint(EMU_HINT_UZELINK,0); EmulatorHint(EMU_HINT_ESP8266,1);
    DDRA|=_BV(PA6); /* Standard Uzenet module enable, as in 8266Tool. */
#endif
    baud(372); /* Saved ESP boot baud: 9600, 8N1. */
}
static void bootstrap(uint16_t time) {
    uint16_t age=(uint16_t)(time-net.stage_at);
    if(age>(net.boot==8?30000:5000)) { fail(); return; }
    while(!IsUartRxBufferEmpty()) {
        int16_t b=UartReadChar(); if(b<0) break;
        if(net.boot==8 && b=='>') net.ready=1;
        if(net.boot==4 || net.boot==7) {
            uint8_t expected=pgm_read_byte(PSTR("\r\nOK\r\n")+net.matched);
            net.matched=b==expected?net.matched+1:(b=='\r'?1:0);
            if(net.matched==6) { net.ready=1; net.matched=0; }
        }
    }
    const char *s=0;
    uint8_t next=net.boot+1;
    if(net.boot==1) { if(age<1105) return; s=PSTR("+++"); }
    else if(net.boot==2) {
        if(!tx_idle()) return;
        net.boot=3; net.stage_at=time; return;
    } else if(net.boot==3) { if(age<1105) return; s=PSTR("AT\r\n"); }
    else if(net.boot==4) {
        if(!net.ready) {
            if((uint16_t)(time-net.last_reply)<510) return;
            s=PSTR("AT\r\n"); next=4;
        } else s=PSTR("AT+UART_CUR=57600,8,1,0,0\r\n");
    }
    else if(net.boot==5) {
        if(!tx_idle()) return;
        if(!net.ready) { net.ready=1; net.last_reply=time; }
        if((uint16_t)(time-net.last_reply)<102) return;
        baud(61); net.boot=6; net.ready=0; net.stage_at=time; return;
    } else if(net.boot==6) s=PSTR("AT\r\n");
    else if(net.boot==7) {
        if(!net.ready) {
            if((uint16_t)(time-net.last_reply)<510) return;
            s=PSTR("AT\r\n"); next=7;
        } else s=PSTR("AT+CIPSEND\r\n");
    }
    else if(net.boot==8) {
        if(!net.ready) {
            if((uint16_t)(time-net.last_reply)<1020) return;
            s=PSTR("AT+CIPSEND\r\n"); next=8;
        } else {
        if(!tx_idle()) return;
        uint8_t *setup=net.serial.tx;
        InitUartRxBuffer(); InitUartTxBuffer();
        if(setup[21]&0x10) { kd_enter(setup,net.pad.local_bytes,time); return; }
        ump_begin(&net.serial,&net.pad,setup,time,7,2);
        net.boot=net.ready=0; net.last_reply=time; return;
        }
    }
    if(!s) return;
    uint8_t b;
    while((b=pgm_read_byte(s+net.sent))!=0) {
        if(UartSendChar(b)!=0) return;
        net.sent++;
    }
    net.sent=net.matched=net.ready=0; net.last_reply=time;
    if(next!=net.boot) { net.boot=next; net.stage_at=time; }
}
uint8_t kn_phase(void) {
    if(kittyTransportMode==KT_ROSTER)return KN_LOBBY;
    if(kittyTransportMode==KT_DROP) return kd_phase();
    if(kittyTransportMode!=KT_ONLINE) return KN_OFF;
    if(net.boot) return KN_BOOT;
    switch(net.pad.phase) {
        case UMP_OFF: return KN_OFF;
        case UMP_ROOM: return KN_ROOM;
        case UMP_RUN: return KN_RUN;
        case UMP_WAIT: return KN_WAIT;
        case UMP_FAILED: return KN_ERROR;
        default: return KN_MATCH;
    }
}
void kn_poll(void) {
    if(kittyTransportMode==KT_ROSTER) {kr_poll();return;}
    if(kittyTransportMode==KT_DROP) { kd_poll(); return; }
    if(kittyTransportMode!=KT_ONLINE) return;
    if(!net.pad.phase || net.pad.phase==UMP_FAILED) return;
    uint16_t time=now();
    if(net.boot) { bootstrap(time); return; }
    /* Learn the negotiated delay once, before releasing ROOM. Retain exact
     * sampled inputs for display replay; neutral startup grants consume no
     * local sample. NET_STATUS is a bounded 23-byte decoded reply. */
    if(net.pad.phase==UMP_ROOM && !net.ready && !net.serial.pending && !net.serial.length) {
        net.request[2]=UM_NET_STATUS;
        if(um_request(&net.serial,net.request,0)) { net.ready=1; statusRaster(1); }
    }
    if(((net.pad.phase==UMP_ROOM && net.ready==2) || net.pad.phase==UMP_RUN) && net.check!=2) {
        /* Preserve the grant and keep PA7 paused, but finish any retained TX. */
        ump_poll(&net.serial,&net.pad,time,32);
        if((uint16_t)(time-net.last_reply)>15000) { net.error=11; fail(); }
        return;
    }
    /* ROOM is at most 10 body bytes; escaped record plus seven-byte tail
     * fits the 31 usable RX bytes. Four-seat RUN and CHECK are smaller. */
    um_flow(&net.serial,(uint8_t)(UART_RX_BUFFER_SIZE-1-UartUnreadCount()));
    ump_poll(&net.serial,&net.pad,time,32);
    if(net.pad.phase==UMP_FAILED) { fail(); return; }
    uint8_t budget=64;
    while(budget-- && !IsUartRxBufferEmpty() &&
          ((net.pad.phase!=UMP_ROOM && net.pad.phase!=UMP_RUN) ||
           (net.pad.phase==UMP_ROOM && net.ready==1) || net.check==2)) {
        int16_t b=UartReadChar(); if(b<0) break;
        uint8_t n=um_byte(&net.serial,(uint8_t)b);
        if(!n) continue;
        net.last_reply=time;
        uint8_t *v=net.serial.rx.data;
        if(net.pad.phase==UMP_ROOM && net.ready==1) {
            if(n!=23 || v[0]!=UM_REPLY || v[2]!=UM_OK || v[6]!=net.seat ||
               v[7]!=(1<<net.pad.all_bytes)-1 || v[10]<1 || v[10]>4) { fail(); break; }
            net.preview_prefix=v[10]; net.ready=2; statusRaster(0);
        } else if(net.check==2) {
            if(n!=3 || v[0]!=UM_REPLY || (v[2]!=UM_OK && v[2]!=0)) { fail(); break; }
            net.check=v[2]==UM_OK?0:1;
        } else {
            /* A Room lease/backend can expire while the user waits. Renew
             * matchmaking automatically; the borrowed START workspace is still
             * available until ROOM. Real protocol/metadata errors remain errors. */
            if(net.pad.phase==UMP_CONNECT && n==4 && v[2]==UM_ERROR && v[3]==4) {
                uint8_t *setup=net.serial.tx;
                uint8_t local=net.pad.local_bytes,total=net.pad.all_bytes;
                kn_close(); kn_begin(setup,local,total); return;
            }
            ump_accept(&net.serial,&net.pad,n);
            if(net.pad.phase==UMP_ROOM && (v[4]!=(1<<net.pad.all_bytes)-1 || v[5]!=1)) fail();
            /* ump_accept validates the local mask and seat count. Mixed
             * 1+2+1 layouts can assign the middle pair (mask 6). */
            if(net.pad.phase==UMP_ROOM) net.seat=v[3];
            if(net.pad.phase==UMP_RUN) {
                for(uint8_t i=0;i<net.pad.all_bytes;i++) {
                    uint8_t pad=v[3+i];
                    if(net.pad.all_bytes==2) { if((pad&0x70) && !(pad&128)) fail(); }
                    else if(pad&~15) fail();
                }
            }
        }
    }
    if((net.pad.phase==UMP_ROOM && net.ready==2) || net.pad.phase==UMP_RUN) um_flow(&net.serial,0);
    else um_flow(&net.serial,(uint8_t)(UART_RX_BUFFER_SIZE-1-UartUnreadCount()));
    /* Deferred START intentionally sends no reply while seats are empty.
     * Waiting for players has no game deadline, including across clock wrap. */
    if(net.pad.phase!=UMP_CONNECT && (uint16_t)(time-net.last_reply)>15000) { net.error=11; fail(); }
}
uint8_t kn_error(void) { return kn_dropin()?10:net.error; }
uint8_t kn_room_ready(void) {
    if(kn_dropin()) return kittyTransport.drop.phase==KD_ROOM;
    return net.pad.phase==UMP_ROOM && net.ready==2 && !net.serial.pending && !net.serial.length;
}
uint8_t kn_seat(void) {
    uint8_t seat=0,mask=kn_dropin()?kittyTransport.drop.seat:net.seat;
    while(mask && !(mask&1)) { mask>>=1; seat++; }
    return seat;
}
uint8_t kn_local_port(uint8_t seat) {
    if(kn_dropin()) return 255; // Drop-in cat ownership is mapped by the frontend.
    if(seat>=4 || !(net.seat&(1<<seat))) return 255;
    return __builtin_popcount(net.seat&((1<<seat)-1));
}
uint8_t kn_local_count(void) { return kn_dropin()?kittyTransport.drop.locals&3:net.pad.local_bytes; }
uint8_t kn_player_count(void) { return kn_dropin()?4:net.pad.all_bytes; }
uint8_t kn_hash_due(void) { return kn_dropin()?kittyTransport.drop.work.run.check:net.check==1; }
void kn_inputs(uint8_t pads[4]) {
    if(kn_dropin()) memcpy(pads,kittyTransport.drop.serial.rx.data+3,4);
    else { memset(pads,0,4); memcpy(pads,net.serial.rx.data+3,net.pad.all_bytes); }
}
uint8_t kn_preview_count(void) { return kn_dropin()?kittyTransport.drop.work.run.count:net.preview_count; }
uint8_t kn_preview_prefix(void) { return kn_dropin()?kittyTransport.drop.work.run.prefix:net.preview_prefix; }
uint8_t kn_preview_input(uint8_t index,uint8_t port) {
    if(kn_dropin()) return (kittyTransport.drop.work.run.preview[index]>>(port*4))&(port?7:15);
    return (net.preview[index]>>(port*4))&((port && net.pad.all_bytes==2 && net.pad.local_bytes==1)?7:15); }
void kn_stepped(void) {
    if(kn_dropin()) { kd_stepped(); return; }
    if(net.preview_prefix) net.preview_prefix--;
    else if(net.preview_count) {
        net.preview_count--; memmove(net.preview,net.preview+1,net.preview_count);
    }
    if((++net.grants&63)==0) net.check=1;
}
uint8_t kn_advance(const uint8_t local[2],uint32_t hash) {
    if(kn_dropin()) return kd_advance(local[0],hash);
    if(net.serial.pending || net.serial.length || net.pad.phase==UMP_FAILED) return 0;
    if(net.check==1) {
        net.request[2]=UM_CHECK;
        for(uint8_t i=0;i<4;i++) net.request[3+i]=(uint8_t)(hash>>(i*8));
        if(um_request(&net.serial,net.request,4)) {
            net.check=2;
            um_flow(&net.serial,(uint8_t)(UART_RX_BUFFER_SIZE-1-UartUnreadCount()));
            ump_poll(&net.serial,&net.pad,now(),32);
        }
        return 0;
    }
    if(net.check) return 0;
    if(net.preview_count>=sizeof(net.preview)) { fail(); return 0; }
    uint8_t sent=ump_exchange(&net.serial,&net.pad,net.request,local);
    if(sent) {
        net.preview[net.preview_count++]=local[0]|(net.pad.local_bytes==2?local[1]<<4:0);
        um_flow(&net.serial,(uint8_t)(UART_RX_BUFFER_SIZE-1-UartUnreadCount()));
        ump_poll(&net.serial,&net.pad,now(),32);
    }
    return sent;
}
void kn_close(void) {
    if(kittyTransportMode==KT_ROSTER)kr_close();
    if(kn_dropin()) { kd_close(); kittyTransportMode=KT_ONLINE; net.pad.phase=UMP_FAILED; net.ready=0; }
    if(kittyTransportMode!=KT_ONLINE) return;
    if(net.pad.phase==UMP_ROOM && net.ready==1) statusRaster(0);
    /* Always release GPIO0 before a reset; a lost/absent module must not
     * prevent local play. Saved provisioning and boot baud are unchanged. */
    um_abort(&net.serial);
#ifdef __AVR__
    UCSR0B=0; PORTD&=(uint8_t)~_BV(PD3); DDRD|=_BV(PD3);
    WaitVsync(2); DDRD&=(uint8_t)~_BV(PD3);
#endif
    baud(372); memset(&net,0,sizeof(net));
    kittyTransportMode=KT_OFF;
}
