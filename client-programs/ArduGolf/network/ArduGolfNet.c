/* UART-v4 reliable OOB adapter, derived from MiniGolf's MgNet.c.
 * Shared transport sources: uzenet-main/custom-firmware (GPL-3.0-or-later).
 * Requests and queued messages remain immutable through retries and TX. */
#include "ArduGolfNet.h"
#include "un_minimal.h"
#ifdef AG_NET_HOST_TEST
#include "host_platform.h"
#else
#include <uzebox.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#endif
#include "un_cancel.h"
#include <string.h>

/* uartFast.s pauses PA7 inside the mixer before a slow renderer/EEPROM write
 * can fill the ring. Foreground alone resumes it after draining. */
volatile uint8_t uart_rx_pause_level;
static struct {
    UnMinimal serial;
    uint8_t request[26], tx[17], rx[17];
    uint8_t phase, seat, op, tx_length, tx_stage, rx_offset, rx_ready, reading, ready;
    uint16_t sent_at, started, last_read;
    uint32_t compatibility;
} net;
static uint16_t now(void) { return (uint16_t)(GetVsyncCounter()*17u); }
uint8_t um_write(uint8_t b) { return UartSendChar(b)==0; }
void um_drive(uint8_t low) {
    PORTA &= (uint8_t)~_BV(PA7);
    if(low) DDRA |= _BV(PA7); else DDRA &= (uint8_t)~_BV(PA7);
}
uint8_t um_pin(void) { return (PINA & _BV(PA7)) != 0; }
static void uart(void) {
    uart_rx_pause_level=0;
    UCSR0B=0; UCSR0A=_BV(U2X0); UBRR0H=0; UBRR0L=30;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    InitUartRxBuffer(); InitUartTxBuffer();
    UCSR0B=_BV(RXEN0)|_BV(TXEN0);
}
static void flow(void) {
    uint8_t saved=SREG; cli();
    /* 13 ESP tail bytes + two hardware bytes + one producer overshoot. */
    uart_rx_pause_level=net.serial.phase>=UM_ENTRY && net.serial.phase<=UM_READY ? 47u : 0u;
    um_flow(&net.serial,(uint8_t)(63u-UartUnreadCount()));
    SREG=saved;
}
void ag_net_fail(void) { um_abort(&net.serial); uart_rx_pause_level=0; net.phase=AG_NET_ERROR; }
static uint8_t request(uint8_t op,const uint8_t *p,uint8_t n) {
    if(net.serial.pending || net.serial.length) return 0;
    net.request[2]=op;
    if(n) memcpy(net.request+3,p,n);
    if(!um_request(&net.serial,net.request,n)) return 0;
    net.op=op; net.sent_at=net.serial.since=now(); return 1;
}
void ag_net_begin(uint32_t compatibility) {
    memset(&net,0,sizeof(net));
    if(!um_session_reusable) {
        /* Cold entry starts after a released-GPIO0 boot, with unsolicited
         * stock UART output drained before the binary entry handshake. */
        um_drive(0);uart_rx_pause_level=0;UCSR0B=0;
        PORTD &= (uint8_t)~_BV(PD3);DDRD |= _BV(PD3);
        WaitVsync(2);DDRD &= (uint8_t)~_BV(PD3);WaitVsync(60);
    }
    uart();
    net.compatibility=compatibility; net.phase=AG_NET_ENTER; net.started=now();
    um_reconnect(&net.serial,now(),13,3);
}
uint8_t ag_net_phase(void) { return net.phase; }
uint8_t ag_net_seat(void) { return net.seat; }
uint8_t ag_net_busy(void) { return net.tx_length; }
uint8_t ag_net_send(const uint8_t p[17]) {
    if(net.phase!=AG_NET_PLAY || net.tx_length) return 0;
    memcpy(net.tx,p,17); net.tx_length=17; net.tx_stage=0; return 1;
}
uint8_t ag_net_receive(uint8_t p[17]) {
    if(!net.rx_ready) return 0;
    memcpy(p,net.rx,17); net.rx_ready=net.rx_offset=0; return 1;
}
static void accept(uint8_t n) {
    uint8_t *v=net.serial.rx.data;
    if(n<3 || v[0]!=UM_REPLY || (v[2] & (UM_ERROR|UM_REPAIR))) { ag_net_fail(); return; }
    if(!(v[2]&UM_OK)) {
        if((v[2]&~UM_OOB) || n!=3) ag_net_fail();
        return;
    }
    switch(net.op) {
    case UM_START: case UM_POLL:
        if(n!=10 || (v[3]!=1 && v[3]!=2) || v[4]!=3 || v[5]!=2) { ag_net_fail(); break; }
        net.seat=v[3]-1u; net.ready=1; break;
    case UM_BARRIER:
        if(n!=3) { ag_net_fail(); break; }
        net.phase=AG_NET_PLAY; break;
    case UM_CHAT_BEGIN:
        if(n!=3) { ag_net_fail(); break; }
        net.tx_stage=1; break;
    case UM_CHAT_WRITE:
        if(n!=3) { ag_net_fail(); break; }
        net.tx_stage=2; break;
    case UM_CHAT_STATUS:
        if(n!=4 || v[3]>2) { ag_net_fail(); break; }
        if(!v[3] && net.tx_stage==2) net.tx_length=net.tx_stage=0;
        break;
    case UM_CHAT_READ: case UM_CHAT_NEXT:
        if(n==3) {
            if(net.op!=UM_CHAT_NEXT || !net.reading || net.rx_offset!=17) { ag_net_fail(); break; }
            net.reading=0; net.rx_ready=1; break;
        }
        if(n<9 || v[3]!=(1u<<(net.seat^1u)) || v[4]!=(1u<<net.seat) ||
           v[5]!=0x47 || v[6]!=17 || v[7]!=net.rx_offset || n-8u>17u-net.rx_offset) {
            ag_net_fail(); break;
        }
        memcpy(net.rx+net.rx_offset,v+8,n-8); net.rx_offset+=n-8; net.reading=1; break;
    default: ag_net_fail(); break;
    }
}
void ag_net_poll(void) {
    if(!net.phase || net.phase==AG_NET_ERROR) return;
    uint16_t time=now();
    flow(); um_poll(&net.serial,time,16);
    for(uint8_t budget=64; budget && !IsUartRxBufferEmpty(); --budget) {
        int16_t b=UartReadChar(); if(b<0) break;
        uint8_t n=um_byte(&net.serial,(uint8_t)b); if(n) accept(n);
        if(net.phase==AG_NET_ERROR) return;
    }
    flow(); time=now();
    if(uart_rx_faults || net.serial.phase==UM_FAULT) { ag_net_fail(); return; }
    if(net.phase!=AG_NET_PLAY && (uint16_t)(time-net.started)>60000u) { ag_net_fail(); return; }
    if(net.serial.pending) {
        if((uint16_t)(time-net.sent_at)>5000u) { ag_net_fail(); return; }
        if((uint16_t)(time-net.serial.since)>=250u && um_retry(&net.serial)) net.serial.since=time;
        return;
    }
    if(net.serial.length || net.serial.phase!=UM_READY) return;
    if(net.phase==AG_NET_ENTER) {
        uint8_t p[21]; memcpy(p,"ARDUGLF1",8);
        uint32_t compat=net.compatibility;
        for(uint8_t i=0;i<4;++i) p[8+i]=(uint8_t)(compat>>(8u*i));
        memset(p+12,0,4); p[16]=1; p[17]=2; p[18]=2; p[19]=p[20]=0;
        if(request(UM_START,p,21)) net.phase=AG_NET_MATCH;
    } else if(net.phase==AG_NET_MATCH) {
        if(net.ready) { uint8_t label=1; request(UM_BARRIER,&label,1); }
        else request(UM_POLL,0,0);
    } else if(net.reading) request(UM_CHAT_NEXT,0,0);
    else if(!net.rx_ready && (uint16_t)(time-net.last_read)>=100u) {
        net.last_read=time; request(UM_CHAT_READ,0,0);
    } else if(net.tx_length) {
        if(!net.tx_stage) { uint8_t p[3]={(uint8_t)(1u<<(net.seat^1u)),0x47,17}; request(UM_CHAT_BEGIN,p,3); }
        else if(net.tx_stage==1) request(UM_CHAT_WRITE,net.tx,17);
        else request(UM_CHAT_STATUS,0,0);
    } else if((uint16_t)(time-net.last_read)>=250u) request(UM_CHAT_STATUS,0,0);
}
void ag_net_close(void) {
    if(net.phase && UM_CANCEL_KERNEL(&net.serial,63u)) { uart(); UCSR0B=0; net.phase=0; return; }
    if(net.phase) {
        um_abort(&net.serial); uart_rx_pause_level=0;
        /* PA7 is released by abort before resetting the ESP. */
        PORTD &= (uint8_t)~_BV(PD3); DDRD |= _BV(PD3);
        WaitVsync(2); DDRD &= (uint8_t)~_BV(PD3);
    }
    uart(); UCSR0B=0; net.phase=0;
}
