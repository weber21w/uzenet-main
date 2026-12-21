#include <string.h>
#include <uzebox.h>
#include "kitty_transport.h"
#include "data/net_compat.h"
#ifdef __AVR__
#include <avr/io.h>
#endif
#define MAGIC 0xa7
enum { HELLO=0x61,READY,INPUT,REQUEST };
static uint8_t crc(const uint8_t *p) {
    uint8_t c=0;
    for(uint8_t i=0;i<8;i++) { c^=p[i]; for(uint8_t b=0;b<8;b++) c=(c<<1)^((c&128)?7:0); }
    return c;
}
static uint8_t localStored(const KittyLink *s,uint16_t f) { return (uint16_t)(s->local_until-f)<KL_SLOTS; }
static void packet(KittyLink *s,uint8_t type,uint16_t frame,uint8_t a,uint8_t b) {
    s->tx[0]=MAGIC; s->tx[1]=type; s->tx[2]=s->session; s->tx[3]=s->session>>8;
    s->tx[4]=frame; s->tx[5]=frame>>8; s->tx[6]=a; s->tx[7]=b; s->tx[8]=crc(s->tx);
    s->tx_pos=0; s->tx_len=9;
}
static void start(KittyLink *s) {
    s->phase=KL_RUNNING; s->started=1; s->frame=0; s->local_until=KL_DELAY-1;
    s->remote_valid=0;
    memset(s->local,0,sizeof(s->local)); memset(s->remote,0,sizeof(s->remote));
    for(uint8_t i=0;i<KL_DELAY;i++) s->remote_valid|=1<<i;
}
void kl_init(KittyLink *s,uint8_t role,uint16_t session) {
    memset(s,0,sizeof(*s)); s->role=role; s->phase=KL_CONNECT;
    if(role==KL_HOST) s->session=session?session:1;
}
static void accept(KittyLink *s) {
    uint8_t type=s->rx[1];
    uint16_t session=(uint16_t)s->rx[2]|((uint16_t)s->rx[3]<<8);
    uint16_t frame=(uint16_t)s->rx[4]|((uint16_t)s->rx[5]<<8);
    uint32_t value=(uint32_t)frame|((uint32_t)s->rx[6]<<16)|((uint32_t)s->rx[7]<<24);
    if(!session || s->phase==KL_FAILED || s->phase==KL_OFF) return;
    if(type==HELLO && s->role==KL_JOIN && s->phase==KL_CONNECT) {
        if(value!=KITTY_NET_COMPAT) { s->phase=KL_FAILED; return; }
        s->session=session; s->ticks=3; return;
    }
    if(session!=s->session) return;
    if(type==READY && s->role==KL_HOST) {
        if(value!=KITTY_NET_COMPAT) { s->phase=KL_FAILED; return; }
        if(s->phase==KL_CONNECT) start(s);
        else if(localStored(s,KL_DELAY)) { s->reply_frame=KL_DELAY; s->reply=1; }
    } else if(type==INPUT) {
        if((s->rx[6]|s->rx[7])&~15) { s->phase=KL_FAILED; return; }
        if(s->phase==KL_CONNECT && s->role==KL_JOIN && frame<KL_SLOTS) start(s);
        if(s->phase!=KL_RUNNING || (uint16_t)(frame-s->frame)>=KL_SLOTS) return;
        uint8_t slot=frame&(KL_SLOTS-1);
        if(!(s->remote_valid&(1<<slot))) {
            s->remote[slot][0]=s->rx[6]; s->remote[slot][1]=s->rx[7]; s->remote_valid|=1<<slot;
        }
    } else if(type==REQUEST && s->phase==KL_RUNNING && localStored(s,frame)) { s->reply_frame=frame; s->reply=1; }
}
void kl_feed(KittyLink *s,uint8_t b) {
    if(!s->rx_len && b!=MAGIC) return;
    s->rx[s->rx_len++]=b;
    if(s->rx_len<9) return;
    if(s->rx[8]==crc(s->rx)) { accept(s); s->rx_len=0; }
    else {
        memmove(s->rx,s->rx+1,8); s->rx_len=8;
        while(s->rx_len && s->rx[0]!=MAGIC) { s->rx_len--; memmove(s->rx,s->rx+1,s->rx_len); }
    }
}
uint8_t kl_tx(KittyLink *s,uint8_t *b) {
    if(!s->tx_len) return 0;
    *b=s->tx[s->tx_pos++]; if(s->tx_pos==s->tx_len) s->tx_len=0; return 1;
}
uint8_t kl_step(KittyLink *s,const uint8_t local[2],uint8_t all[4]) {
    s->ticks++;
    if(s->phase==KL_CONNECT) {
        if(!s->tx_len && !(s->ticks&3)) {
            uint32_t c=KITTY_NET_COMPAT;
            if(s->role==KL_HOST || s->session) packet(s,s->role==KL_HOST?HELLO:READY,c,c>>16,c>>24);
        }
        return KL_WAIT;
    }
    if(s->phase!=KL_RUNNING) return KL_WAIT;
    if(s->started) { s->started=0; return KL_START; }
    uint16_t future=s->frame+KL_DELAY;
    if(!s->tx_len) {
        if(s->reply) {
            if(localStored(s,s->reply_frame)) { uint8_t i=s->reply_frame&(KL_SLOTS-1); packet(s,INPUT,s->reply_frame,s->local[i][0],s->local[i][1]); }
            s->reply=0;
        } else if(!localStored(s,future)) {
            uint8_t i=future&(KL_SLOTS-1);
            s->local[i][0]=local[0]; s->local[i][1]=local[1]; s->local_until=future;
            packet(s,INPUT,future,local[0],local[1]);
        } else if(!(s->remote_valid&(1<<(s->frame&(KL_SLOTS-1)))) && !(s->ticks&3)) packet(s,REQUEST,s->frame,0,0);
    }
    uint8_t i=s->frame&(KL_SLOTS-1);
    if(!localStored(s,future) || !(s->remote_valid&(1<<i))) return KL_WAIT;
    uint8_t seat=s->role==KL_HOST?0:2;
    all[seat]=s->local[i][0]; all[seat+1]=s->local[i][1];
    all[seat^2]=s->remote[i][0]; all[(seat^2)+1]=s->remote[i][1];
    s->remote_valid&=~(1<<i); s->frame++; return KL_FRAME;
}
#ifndef KITTY_LINK_PROTOCOL_ONLY
static void uartReset(void) {
#ifdef __AVR__
    UCSR0B=0; UCSR0A=_BV(U2X0); UBRR0H=1; UBRR0L=116; /* 372: ~9600 baud */
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00); UCSR0B=_BV(RXEN0)|_BV(TXEN0);
#endif
    InitUartRxBuffer(); InitUartTxBuffer();
}
void kl_begin(uint8_t role,uint16_t session) {
    kittyTransportMode=KT_CABLE; kl_init(&kittyTransport.cable,role,session);
    kittyTransport.cable.last_progress=GetVsyncCounter();
#ifdef __AVR__
    /* Hold an installed ESP in reset while the cable owns TX/RX. */
    PORTD&=(uint8_t)~_BV(PD3); DDRD|=_BV(PD3);
    DDRA&=(uint8_t)~_BV(PA7); PORTA&=(uint8_t)~_BV(PA7);
    EmulatorHint(EMU_HINT_ESP8266,0); EmulatorHint(EMU_HINT_UZELINK,1);
#endif
    uartReset();
}
uint8_t kl_phase(void) { return kittyTransportMode==KT_CABLE?kittyTransport.cable.phase:KL_OFF; }
uint8_t kl_seat(void) { return kittyTransport.cable.role==KL_HOST?0:2; }
void kl_poll(void) {
    if(kittyTransportMode!=KT_CABLE) return;
    KittyLink *s=&kittyTransport.cable;
    uint8_t budget=32;
    while(budget-- && !IsUartRxBufferEmpty()) {
        int16_t b=UartReadChar(); if(b<0) break;
        kl_feed(s,b);
    }
    while(s->tx_len) {
        if(UartSendChar(s->tx[s->tx_pos])!=0) break;
        if(++s->tx_pos==s->tx_len) s->tx_len=0;
    }
    if((uint16_t)(GetVsyncCounter()-s->last_progress)>900) s->phase=KL_FAILED;
}
uint8_t kl_tick(const uint8_t local[2],uint8_t all[4]) {
    uint8_t step=kl_step(&kittyTransport.cable,local,all);
    if(step!=KL_WAIT) kittyTransport.cable.last_progress=GetVsyncCounter();
    return step;
}
uint8_t kl_preview_count(void) {
    const KittyLink *s=&kittyTransport.cable;
    uint16_t n=(uint16_t)(s->local_until-s->frame+1);
    return kl_phase()==KL_RUNNING && n<=KL_DELAY+1?n:0;
}
uint8_t kl_preview_input(uint8_t index,uint8_t port) {
    const KittyLink *s=&kittyTransport.cable;
    return s->local[(s->frame+index)&(KL_SLOTS-1)][port];
}
void kl_close(void) {
    if(kittyTransportMode!=KT_CABLE) return;
    kittyTransportMode=KT_OFF;
#ifdef __AVR__
    UCSR0B=0; DDRD&=(uint8_t)~_BV(PD3);
    EmulatorHint(EMU_HINT_UZELINK,0);
#endif
    uartReset(); memset(&kittyTransport,0,sizeof(kittyTransport));
}
#endif
