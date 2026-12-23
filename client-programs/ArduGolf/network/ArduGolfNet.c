/* Uzenet UART-v4 reliable OOB adapter for ArduGolf:
 * - Binary PA7 entry (9600 bps with cold-boot retries and 115200 fallback)
 * - Live UN_SET_BAUD(149148, max_batch=12) with 5-byte 115200 bps fallback
 * - PD1 idle-high TX guard before disabling USART0
 * - Warm UM_CANCEL session reuse across matches
 * - UE_NOT_READY (code 3) UM_START retry for deferred/UzeNet-only saved links
 * - UM_STATUS_TEXT v2 status and failure diagnostics
 * Shared transport sources: uzenet-main/custom-firmware (GPL-3.0-or-later).
 * Requests and queued messages remain immutable through retries and TX. */
#include "ArduGolfNet.h"
#include "un_minimal.h"
#ifdef AG_NET_HOST_TEST
#include "host_platform.h"
#elif defined(AG_COPROC_BUILD)
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include "../coproc/ag_config.h"
#include "../coproc/ag_coproc.h"
#include "uzenet_rom_identity.h"
UZENET_ROM_IDENTITY_DEFINE(ag_rom_identity, "ARDUGLF1", AG_ROM_BUILD);
extern volatile uint16_t g_scanline;
extern uint16_t ag_vblank_counter(void);
extern void ag_wait_vblank(void);
#else
#include <uzebox.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include "uzenet_rom_identity.h"
UZENET_ROM_IDENTITY_DEFINE(ag_rom_identity, "ARDUGLF1", AG_ROM_BUILD);
#endif
#include "un_cancel.h"
#include <string.h>

#define AG_UBRR_9600   0u   /* UBRR0H=1, UBRR0L=116 (372 => 9600 bps) */
#define AG_UBRR_895K   3u   /* 28636360 / (8 * 4)  = 894886.3 bps (coproc online) */
#define AG_UBRR_149148 23u  /* 28636360 / (8 * 24) = 149147.7 bps */
#define AG_UBRR_115200 30u  /* 28636360 / (8 * 31) = 115469.2 bps */
#define AG_STATUS_COLS 20u
#define AG_STATUS_ROWS 2u
#define AG_STATUS_MAX  33u

enum {
    AG_SUB_NONE = 0,
    AG_SUB_BAUD_TURBO,
    AG_SUB_BAUD_FAST,
    AG_SUB_BAUD_FALL,
    AG_SUB_BAUD_SETTLE,
    AG_SUB_START_RETRY,
    AG_SUB_FAIL_STATUS
};

#define AG_F_UART_ON      0x01u
#define AG_F_ENTRY_115200 0x02u
#define AG_F_NO_STATUS    0x04u
#define AG_F_WANT_STATUS  0x08u
#define AG_F_HAS_STATUS   0x10u
#define AG_F_BAUD_DONE    0x20u

/* uartFast.s pauses PA7 inside the mixer before a slow renderer/EEPROM write
 * can fill the ring. Foreground alone resumes it after draining. */
volatile uint8_t uart_rx_pause_level;
static struct {
    UnMinimal serial;
    uint8_t request[26];
    /* Status text shares tx+rx storage (34 bytes); gameplay never reads status
     * text and connecting/error screens never queue gameplay packets. */
    union {
        struct { uint8_t tx[17], rx[17]; } msg;
        char status[34];
    } buf;
    uint8_t phase, seat, op, tx_length, tx_stage, rx_offset, rx_ready, reading, ready;
    uint8_t ubrr, sub, error, entry_tries, last_sphase, st_off, flags;
    uint16_t sent_at, started, last_read;
    uint32_t compatibility;
} net;
static uint8_t net_saved_ubrr;

#ifdef AG_COPROC_BUILD
static volatile uint8_t uart_rx_faults;
static uint16_t now(void) { return (uint16_t)(ag_vblank_counter()*17u); }
static uint8_t ag_net_vblank_safe(void) {
    uint16_t a, b;
    do { a = g_scanline; b = g_scanline; } while (a != b);
    return (a >= VBLANK_LINE || (a >= 9u && a <= 36u)) ? 1u : 0u;
}
uint8_t um_write(uint8_t b) { ag_uart_tx_u8(b); return 1u; }
void um_drive(uint8_t low) {
    PORTA &= (uint8_t)~_BV(PA7);
    if(low) DDRA |= _BV(PA7); else DDRA &= (uint8_t)~_BV(PA7);
}
uint8_t um_pin(void) { return (PINA & _BV(PA7)) != 0; }
static uint16_t ubrr_u16(uint8_t ubrr) { return ubrr ? (uint16_t)ubrr : UBRR_9600; }
static void uart_cfg(uint8_t ubrr, uint8_t enable_rxtx) {
    uart_rx_pause_level=0;
    uart_rx_faults=0;
    ag_uart_cfg_ubrr(ubrr_u16(ubrr), enable_rxtx);
    g_uart_isr_catch_en = enable_rxtx ? 1u : 0u;
    if(enable_rxtx) net.flags |= AG_F_UART_ON;
    else net.flags &= (uint8_t)~AG_F_UART_ON;
}
static void esp_reset(void) {
    um_drive(0); uart_rx_pause_level=0;
    g_uart_isr_catch_en = 0u;
    PORTD |= _BV(PD1); DDRD |= _BV(PD1);
    UCSR0B=0; net.flags &= (uint8_t)~AG_F_UART_ON;
    PORTD &= (uint8_t)~_BV(PD3); DDRD |= _BV(PD3);
    ag_wait_vblank(); ag_wait_vblank();
    DDRD &= (uint8_t)~_BV(PD3);
}
static uint8_t ag_rx_empty(void) { return ag_uart_rx_count() == 0u; }
static int16_t ag_rx_read(void) {
    if(net.serial.phase == UM_READY && (UCSR0A & _BV(DOR0))) uart_rx_faults = 1u;
    return ag_uart_rx_pop();
}
static void flow(void) {
    uint8_t saved=SREG; cli();
    if(net.sub==AG_SUB_BAUD_SETTLE || !ag_net_vblank_safe()) {
        uart_rx_pause_level=0;
        um_flow(&net.serial,0);
    } else {
        uint8_t cnt = ag_uart_rx_count();
        uint8_t free_b = (cnt < 63u) ? (uint8_t)(63u - cnt) : 0u;
        um_flow(&net.serial, free_b);
    }
    SREG=saved;
}
void ag_net_isr_pause_if_active(void) {
    if(net.phase && net.serial.phase >= UM_ENTRY && net.serial.phase <= UM_READY) {
        um_drive(0);
        net.serial.ready = 0;
    }
}
uint8_t ag_net_coproc_idle(void) {
    return (net.phase >= AG_NET_MATCH && net.phase <= AG_NET_PLAY &&
            (net.flags & AG_F_BAUD_DONE) && net.sub == AG_SUB_NONE &&
            net.serial.phase == UM_READY && !net.serial.pending &&
            !net.serial.length && !uart_rx_faults) ? 1u : 0u;
}
uint16_t ag_net_active_ubrr(void) { return ubrr_u16(net.ubrr); }
uint8_t  ag_net_reusable(void)    { return um_session_reusable; }
static void accept(uint8_t n);
void ag_net_pause_for_coproc(void) {
    if(!net.phase) return;
    while(net.serial.length) um_poll(&net.serial, now(), 32u);
    um_flow(&net.serial, 0u);
    /* Drain any last in-flight PA7 batch byte before issuing 0xA5 coproc traffic. */
    for(uint16_t spin = 0; spin < 600u; spin++) {
        int16_t b = ag_rx_read();
        if(b >= 0) {
            uint8_t n = um_byte(&net.serial, (uint8_t)b);
            if(n) accept(n);
            spin = 0u;
        }
    }
}
#else
static uint16_t now(void) { return (uint16_t)(GetVsyncCounter()*17u); }
uint8_t um_write(uint8_t b) { return UartSendChar(b)==0; }
void um_drive(uint8_t low) {
    PORTA &= (uint8_t)~_BV(PA7);
    if(low) DDRA |= _BV(PA7); else DDRA &= (uint8_t)~_BV(PA7);
}
uint8_t um_pin(void) { return (PINA & _BV(PA7)) != 0; }
static void uart_cfg(uint8_t ubrr, uint8_t enable_rxtx) {
    uart_rx_pause_level=0;
    /* Hold PD1 (AVR TX) idle-high before disabling USART0 so the ESP never
     * sees a low break during PA7 entry or baud switch. */
    PORTD |= _BV(PD1); DDRD |= _BV(PD1);
    UCSR0B=0;
    while(UCSR0A & _BV(RXC0)) { uint8_t b=UDR0; (void)b; }
    UCSR0A=_BV(U2X0);
    UBRR0H=(uint8_t)!ubrr;
    UBRR0L=ubrr ? ubrr : 116u;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    InitUartRxBuffer(); InitUartTxBuffer();
    uart_rx_faults=0;
    if(enable_rxtx) {
        UCSR0B=_BV(RXEN0)|_BV(TXEN0);
        net.flags |= AG_F_UART_ON;
    } else {
        net.flags &= (uint8_t)~AG_F_UART_ON;
    }
}
static void esp_reset(void) {
    /* PA7 is released before asserting ESP reset so GPIO0 stays high. */
    um_drive(0); uart_rx_pause_level=0;
    PORTD |= _BV(PD1); DDRD |= _BV(PD1);
    UCSR0B=0; net.flags &= (uint8_t)~AG_F_UART_ON;
    PORTD &= (uint8_t)~_BV(PD3); DDRD |= _BV(PD3);
    WaitVsync(2); DDRD &= (uint8_t)~_BV(PD3);
}
static uint8_t ag_rx_empty(void) { return IsUartRxBufferEmpty(); }
static int16_t ag_rx_read(void)  { return UartReadChar(); }
static void flow(void) {
    uint8_t saved=SREG; cli();
    if(net.sub==AG_SUB_BAUD_SETTLE) {
        uart_rx_pause_level=0;
        um_flow(&net.serial,0);
    } else {
        /* 13 ESP tail bytes + two hardware bytes + one producer overshoot. */
        uint8_t pause=0u;
        if(net.serial.phase>=UM_ENTRY && net.serial.phase<=UM_READY && net.serial.reserve<63u)
            pause=(uint8_t)(63u-net.serial.reserve);
        uart_rx_pause_level=pause;
        um_flow(&net.serial,(uint8_t)(63u-UartUnreadCount()));
    }
    SREG=saved;
}
#endif
static void fail_final(uint8_t code) {
    net.error=code; net.sub=AG_SUB_NONE;
    um_abort(&net.serial); uart_rx_pause_level=0;
    net_saved_ubrr=0; um_session_reusable=0;
    net.phase=AG_NET_ERROR;
}
static void fail_with_status(uint8_t code) {
    if(net.phase==AG_NET_ERROR) return;
    if(net.serial.phase==UM_READY && !(net.flags & AG_F_NO_STATUS) &&
       net.sub!=AG_SUB_FAIL_STATUS && !uart_rx_faults && !net.serial.pending && !net.serial.length) {
        net.error=code;
        net.tx_length=net.tx_stage=net.rx_offset=net.rx_ready=net.reading=0;
        net.buf.status[0]='\0';
        net.flags &= (uint8_t)~AG_F_HAS_STATUS;
        net.flags |= AG_F_WANT_STATUS;
        net.st_off=0u;
        net.sub=AG_SUB_FAIL_STATUS;
        net.sent_at=now();
        return;
    }
    fail_final(code);
}
void ag_net_fail(void) { fail_final(24u); }
static uint8_t request(uint8_t op,const uint8_t *p,uint8_t n) {
    if(net.serial.pending || net.serial.length) return 0;
    net.request[2]=op;
    if(n) memcpy(net.request+3,p,n);
    if(!um_request(&net.serial,net.request,n)) return 0;
    net.op=op; net.sent_at=net.serial.since=now(); return 1;
}
static uint8_t send_start(void) {
    uint8_t p[21]; memcpy(p,"ARDUGLF1",8);
    uint32_t compat=net.compatibility;
    for(uint8_t i=0;i<4;++i) p[8+i]=(uint8_t)(compat>>(8u*i));
    memset(p+12,0,4); p[16]=1; p[17]=2; p[18]=2; p[19]=p[20]=0;
    return request(UM_START,p,21);
}
static uint8_t send_status_text(void) {
    uint8_t p[4]={AG_STATUS_COLS, AG_STATUS_ROWS,
        (uint8_t)(UM_TXT_WAIT_OPPONENT|UM_TXT_PREFER_NAME|UM_TXT_SHOW_CODE),
        net.st_off};
    return request(UM_STATUS_TEXT,p,4);
}
static uint8_t start_baud(uint8_t tier) {
#ifdef AG_COPROC_BUILD
    uint32_t baud = (tier == 0u) ? 894886UL : (tier == 1u ? 149148UL : 115200UL);
    uint8_t cap   = (tier <= 1u) ? 12u : 0u;
    uint8_t sub   = (tier == 0u) ? AG_SUB_BAUD_TURBO : (tier == 1u ? AG_SUB_BAUD_FAST : AG_SUB_BAUD_FALL);
#else
    uint32_t baud = (tier == 0u) ? 149148UL : 115200UL;
    uint8_t cap   = (tier == 0u) ? 12u : 0u;
    uint8_t sub   = (tier == 0u) ? AG_SUB_BAUD_FAST : AG_SUB_BAUD_FALL;
#endif
    if(!um_set_baud_cap(&net.serial,net.request,baud,cap)) return 0;
    net.sub=sub;
    net.sent_at=net.serial.since=now();
    return 1;
}
void ag_net_begin(uint32_t compatibility) {
#ifndef AG_NET_HOST_TEST
    UZENET_ROM_IDENTITY_KEEP(ag_rom_identity);
#endif
    uint8_t reuse_ubrr=um_session_reusable ? net_saved_ubrr : 0u;
    memset(&net,0,sizeof(net));
    net.compatibility=compatibility; net.phase=AG_NET_ENTER;
    net.started=net.last_read=now();
    if(reuse_ubrr==AG_UBRR_895K || reuse_ubrr==AG_UBRR_149148 || reuse_ubrr==AG_UBRR_115200) {
        net.ubrr=reuse_ubrr; net.flags=AG_F_BAUD_DONE;
        uart_cfg(reuse_ubrr,1u);
        um_reconnect(&net.serial,net.started,13u,3u);
    } else {
        um_session_reusable=0; net_saved_ubrr=0;
        net.ubrr=AG_UBRR_9600;
        uart_cfg(AG_UBRR_9600,0u);
        um_start(&net.serial,net.started,13u,3u);
    }
    net.last_sphase=net.serial.phase;
}
uint8_t ag_net_phase(void) { return net.phase; }
uint8_t ag_net_seat(void) { return net.seat; }
uint8_t ag_net_busy(void) { return net.tx_length; }
uint8_t ag_net_error(void) { return net.error; }
const char *ag_net_status_text(void) {
    return (net.flags & AG_F_HAS_STATUS) ? net.buf.status : (const char *)0;
}
uint8_t ag_net_send(const uint8_t p[17]) {
    if(net.phase!=AG_NET_PLAY || net.sub!=AG_SUB_NONE || net.tx_length) return 0;
    memcpy(net.buf.msg.tx,p,17); net.tx_length=17; net.tx_stage=0; return 1;
}
uint8_t ag_net_receive(uint8_t p[17]) {
    if(!net.rx_ready || net.sub!=AG_SUB_NONE) return 0;
    memcpy(p,net.buf.msg.rx,17); net.rx_ready=net.rx_offset=0; return 1;
}
static void handle_status_text(uint8_t status, uint8_t n, const uint8_t *v) {
    if((status & UM_OK) && n>=7u && v[6]==net.st_off) {
        uint8_t total=v[5]>AG_STATUS_MAX ? AG_STATUS_MAX : v[5];
        uint8_t chunk=(uint8_t)(n-7u), off=net.st_off;
        for(uint8_t i=0;i<chunk && off<total;++i) {
            uint8_t c=v[7u+i];
            if(c>='a' && c<='z') c=(uint8_t)(c-32u);
            else if(c!='\n' && (c<32u || c>126u)) c=' ';
            net.buf.status[off++]=(char)c;
        }
        net.buf.status[off]='\0';
        if(chunk && off<total) {
            net.st_off=off; net.flags |= AG_F_WANT_STATUS;
            return;
        }
        net.st_off=0u; net.flags &= (uint8_t)~AG_F_WANT_STATUS;
        if(net.buf.status[0]) net.flags |= AG_F_HAS_STATUS;
    } else {
        net.flags |= AG_F_NO_STATUS;
        net.flags &= (uint8_t)~AG_F_WANT_STATUS;
        net.st_off=0u;
    }
    if(net.sub==AG_SUB_FAIL_STATUS) fail_final(net.error);
}
static void accept(uint8_t n) {
    uint8_t *v=net.serial.rx.data;
    if(net.sub==AG_SUB_BAUD_TURBO || net.sub==AG_SUB_BAUD_FAST || net.sub==AG_SUB_BAUD_FALL) {
        if(n==6u && v[0]==UN_SET_BAUD_REPLY) {
            net.ubrr=(net.sub==AG_SUB_BAUD_TURBO) ? AG_UBRR_895K :
                     (net.sub==AG_SUB_BAUD_FAST ? AG_UBRR_149148 : AG_UBRR_115200);
            net.sub=AG_SUB_BAUD_SETTLE; net.sent_at=now();
            flow();
            return;
        }
        if(n==3u && v[0]==UN_ERROR && v[1]==UN_SET_BAUD) {
            if(net.sub==AG_SUB_BAUD_TURBO) {
                if(!start_baud(1u)) fail_final(23u);
                return;
            }
            if(net.sub==AG_SUB_BAUD_FAST) {
                if(!start_baud(2u)) fail_final(23u);
                return;
            }
            if(net.ubrr==AG_UBRR_115200) {
                net.sub=AG_SUB_NONE; net.flags |= AG_F_BAUD_DONE;
                return;
            }
            fail_final(23u);
            return;
        }
        if(n==11u && v[0]==0x80u) return;
        fail_final(23u);
        return;
    }
    if(n==11u && v[0]==0x80u) return;
    if(n<3u || v[0]!=UM_REPLY) {
        if(net.sub==AG_SUB_FAIL_STATUS) fail_final(net.error);
        else fail_final(24u);
        return;
    }
    uint8_t status=(uint8_t)(v[2] & (uint8_t)~UM_OOB);
    if(net.op==UM_STATUS_TEXT) { handle_status_text(status,n,v); return; }
    if(status & (UM_ERROR|UM_REPAIR)) {
        uint8_t code=((status & UM_ERROR) && n==4u && v[3]) ? v[3] : 24u;
        if((net.op==UM_START || net.op==UM_POLL) && (status & UM_ERROR) && code==3u &&
           (uint16_t)(now()-net.started)<30000u) {
            net.sub=AG_SUB_START_RETRY; net.sent_at=now();
            if(!(net.flags & AG_F_NO_STATUS)) { net.st_off=0u; net.flags |= AG_F_WANT_STATUS; }
            return;
        }
        fail_with_status(code); return;
    }
    if(!(status & UM_OK)) {
        if(status || n!=3u) { fail_final(24u); return; }
        if(net.phase==AG_NET_MATCH && !net.ready && !(net.flags & AG_F_NO_STATUS)) {
            net.st_off=0u; net.flags |= AG_F_WANT_STATUS;
        }
        return;
    }
    switch(net.op) {
    case UM_START: case UM_POLL:
        if(n!=10u || (v[3]!=1u && v[3]!=2u) || v[4]!=3u || v[5]!=2u) { fail_final(24u); break; }
        net.seat=v[3]-1u; net.ready=1u; net.sub=AG_SUB_NONE;
        net.flags &= (uint8_t)~(AG_F_WANT_STATUS|AG_F_HAS_STATUS);
        break;
    case UM_BARRIER:
        if(n!=3u) { fail_final(24u); break; }
        memset(&net.buf,0,sizeof(net.buf));
        net.flags &= (uint8_t)~(AG_F_WANT_STATUS|AG_F_HAS_STATUS);
        net.phase=AG_NET_PLAY; break;
    case UM_CHAT_BEGIN:
        if(n!=3u) { fail_final(24u); break; }
        net.tx_stage=1u; break;
    case UM_CHAT_WRITE:
        if(n!=3u) { fail_final(24u); break; }
        net.tx_stage=2u; break;
    case UM_CHAT_STATUS:
        if(n!=4u || v[3]>2u) { fail_final(24u); break; }
        if(!v[3] && net.tx_stage==2u) net.tx_length=net.tx_stage=0u;
        break;
    case UM_CHAT_READ: case UM_CHAT_NEXT:
        if(n==3u) {
            if(net.op!=UM_CHAT_NEXT || !net.reading || net.rx_offset!=17u) { fail_final(24u); break; }
            net.reading=0u; net.rx_ready=1u; break;
        }
        if(n<9u || v[3]!=(1u<<(net.seat^1u)) || v[4]!=(1u<<net.seat) ||
           v[5]!=0x47u || v[6]!=17u || v[7]!=net.rx_offset || n-8u>17u-net.rx_offset) {
            fail_final(24u); break;
        }
        memcpy(net.buf.msg.rx+net.rx_offset,v+8,n-8u); net.rx_offset+=n-8u; net.reading=1u; break;
    default: fail_final(24u); break;
    }
}
static void retry_cold_entry(uint16_t time, uint8_t baud_mismatch) {
    net.entry_tries++;
    if(baud_mismatch) {
        net.flags ^= AG_F_ENTRY_115200;
        esp_reset();
    }
    net.ubrr=(net.flags & AG_F_ENTRY_115200) ? AG_UBRR_115200 : AG_UBRR_9600;
    uart_cfg(net.ubrr,0u);
    um_start(&net.serial,time,13u,3u);
    net.last_sphase=net.serial.phase;
}
void ag_net_poll(void) {
    if(!net.phase || net.phase==AG_NET_ERROR) return;
    uint16_t time=now();
    if(net.sub==AG_SUB_BAUD_SETTLE) {
        flow();
        if((uint16_t)(time-net.sent_at)>=34u) {
            uart_cfg(net.ubrr,1u);
            net.sub=AG_SUB_NONE;
            net.flags |= AG_F_BAUD_DONE;
            flow();
        }
        return;
    }
    flow(); um_poll(&net.serial,time,16);
    if(net.phase==AG_NET_ENTER && !(net.flags & AG_F_UART_ON) &&
       net.serial.phase>=UM_LOW_ACK && net.serial.phase<=UM_READY) {
        uart_cfg((net.flags & AG_F_ENTRY_115200) ? AG_UBRR_115200 : AG_UBRR_9600,1u);
    }
#ifdef AG_COPROC_BUILD
    /* At 894,886 bps (11.2 us/byte), poll UCSR0A directly while PA7 is LOW
     * inside the safe VBLANK window, then release PA7 HIGH before returning so
     * no PA7 bytes can ever arrive while active scanout or audio runs! */
    if(net.ubrr == AG_UBRR_895K && net.serial.phase == UM_READY && ag_net_vblank_safe()) {
        while(net.serial.length) um_poll(&net.serial, time, 32u);
        um_flow(&net.serial, 63u);
        uint16_t idle_spins = 0u;
        while(ag_net_vblank_safe() && idle_spins < 900u) {
            int16_t b = ag_rx_read();
            if(b >= 0) {
                idle_spins = 0u;
                uint8_t n = um_byte(&net.serial, (uint8_t)b);
                if(n) {
                    accept(n);
                    if(net.phase==AG_NET_ERROR || net.sub==AG_SUB_BAUD_SETTLE) {
                        um_flow(&net.serial, 0u);
                        return;
                    }
                    if(!net.serial.pending && net.serial.rx.count == 0u) break;
                }
            } else {
                idle_spins++;
            }
        }
        um_flow(&net.serial, 0u);
        /* Drain any final byte in flight after raising PA7 HIGH (~200 us = 18 B @ 895k) */
        for(uint16_t s = 0u; s < 600u; s++) {
            int16_t b = ag_rx_read();
            if(b >= 0) {
                s = 0u;
                uint8_t n = um_byte(&net.serial, (uint8_t)b);
                if(n) {
                    accept(n);
                    if(net.phase==AG_NET_ERROR || net.sub==AG_SUB_BAUD_SETTLE) return;
                }
            }
        }
    } else {
        for(uint8_t budget=64; budget && !ag_rx_empty(); --budget) {
            int16_t b=ag_rx_read(); if(b<0) break;
            uint8_t n=um_byte(&net.serial,(uint8_t)b); if(n) accept(n);
            if(net.phase==AG_NET_ERROR || net.sub==AG_SUB_BAUD_SETTLE) return;
        }
        flow();
    }
    time=now();
#else
    for(uint8_t budget=64; budget && !ag_rx_empty(); --budget) {
        int16_t b=ag_rx_read(); if(b<0) break;
        uint8_t n=um_byte(&net.serial,(uint8_t)b); if(n) accept(n);
        if(net.phase==AG_NET_ERROR || net.sub==AG_SUB_BAUD_SETTLE) return;
    }
    flow(); time=now();
#endif
    if(uart_rx_faults || net.serial.phase==UM_FAULT) {
        if(net.phase==AG_NET_ENTER && !(net.flags & AG_F_BAUD_DONE) &&
           net.sub==AG_SUB_NONE && net.entry_tries<5u) {
            retry_cold_entry(time,(uint8_t)(uart_rx_faults || net.last_sphase>=UM_ENTRY));
            return;
        }
        if(net.sub==AG_SUB_FAIL_STATUS) fail_final(net.error);
        else fail_final(21u);
        return;
    }
    net.last_sphase=net.serial.phase;
    if(net.sub==AG_SUB_FAIL_STATUS && (uint16_t)(time-net.sent_at)>=600u) {
        fail_final(net.error); return;
    }
    if(net.phase!=AG_NET_PLAY && net.sub!=AG_SUB_FAIL_STATUS &&
       (uint16_t)(time-net.started)>60000u) {
        fail_final(22u); return;
    }
    if(net.serial.pending) {
        if(net.sub==AG_SUB_BAUD_TURBO && (uint16_t)(time-net.sent_at)>=750u) {
            net.serial.pending=net.serial.length=0;
            if(!start_baud(1u)) fail_final(23u);
            return;
        }
        if(net.sub==AG_SUB_BAUD_FAST && (uint16_t)(time-net.sent_at)>=750u) {
            net.serial.pending=net.serial.length=0;
            if(!start_baud(2u)) fail_final(23u);
            return;
        }
        if(net.sub==AG_SUB_BAUD_FALL && (uint16_t)(time-net.sent_at)>=2000u) {
            if(net.ubrr==AG_UBRR_115200) {
                net.serial.pending=net.serial.length=0;
                net.sub=AG_SUB_NONE; net.flags |= AG_F_BAUD_DONE;
                return;
            }
            fail_final(23u); return;
        }
        if((uint16_t)(time-net.sent_at)>5000u) {
            if(net.sub==AG_SUB_FAIL_STATUS) fail_final(net.error);
            else fail_final(22u);
            return;
        }
        if((uint16_t)(time-net.serial.since)>=250u && um_retry(&net.serial)) net.serial.since=time;
        return;
    }
    if(net.serial.length || net.serial.phase!=UM_READY) return;
    if(net.sub==AG_SUB_FAIL_STATUS) {
        if(net.flags & AG_F_WANT_STATUS) {
            if(!send_status_text()) fail_final(net.error);
        } else {
            fail_final(net.error);
        }
        return;
    }
    if(net.phase==AG_NET_ENTER) {
        if(!(net.flags & AG_F_BAUD_DONE)) {
            if(net.sub==AG_SUB_NONE) start_baud(0u);
            return;
        }
        if(send_start()) { net.phase=AG_NET_MATCH; net.last_read=time; }
    } else if(net.phase==AG_NET_MATCH) {
        if(net.ready) { uint8_t label=1u; request(UM_BARRIER,&label,1u); }
        else if((net.flags & AG_F_WANT_STATUS) && !(net.flags & AG_F_NO_STATUS)) {
            send_status_text();
        } else if(net.sub==AG_SUB_START_RETRY) {
            if((uint16_t)(time-net.sent_at)>=350u) {
                net.sub=AG_SUB_NONE;
                send_start();
            }
        } else if((uint16_t)(time-net.last_read)>=100u) {
            net.last_read=time; request(UM_POLL,0,0);
        }
    } else if(net.reading) request(UM_CHAT_NEXT,0,0);
    else if(!net.rx_ready && (uint16_t)(time-net.last_read)>=100u) {
        net.last_read=time; request(UM_CHAT_READ,0,0);
    } else if(net.tx_length) {
        if(!net.tx_stage) { uint8_t p[3]={(uint8_t)(1u<<(net.seat^1u)),0x47u,17u}; request(UM_CHAT_BEGIN,p,3u); }
        else if(net.tx_stage==1u) request(UM_CHAT_WRITE,net.buf.msg.tx,17u);
        else request(UM_CHAT_STATUS,0,0);
    } else if((uint16_t)(time-net.last_read)>=250u) request(UM_CHAT_STATUS,0,0);
}
void ag_net_close(void) {
    if(net.phase && net.phase!=AG_NET_ERROR &&
       (net.flags & AG_F_BAUD_DONE) && net.sub==AG_SUB_NONE &&
       net.serial.phase==UM_READY &&
       (net.ubrr==AG_UBRR_895K || net.ubrr==AG_UBRR_149148 || net.ubrr==AG_UBRR_115200) &&
#ifdef AG_COPROC_BUILD
       UM_CANCEL_WAIT(&net.serial,
           ag_net_vblank_safe() ? (uint8_t)(63u - ag_uart_rx_count()) : 0u,
           ag_rx_read(), now(), ag_wait_vblank())
#else
       UM_CANCEL_KERNEL(&net.serial,63u)
#endif
    ) {
        net_saved_ubrr=net.ubrr;
#ifdef AG_COPROC_BUILD
        /* Keep UART RX/TX alive for idle-boundary 0xA5 coproc rendering while
         * PA7 stays parked in warm reusable mode! */
        uart_cfg(net.ubrr,1u);
#else
        uart_cfg(net.ubrr,0u);
#endif
        net.phase=AG_NET_OFF;
        return;
    }
    net_saved_ubrr=0; um_session_reusable=0;
    if(net.phase) {
        um_abort(&net.serial);
        esp_reset();
    }
    uart_cfg(AG_UBRR_9600,0u);
    net.phase=AG_NET_OFF;
}
