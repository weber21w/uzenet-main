/* Four-slot lockstep with host snapshots at bot-replacement boundaries.
 * Pure binary PA7 entry (9600 -> UN_SET_BAUD 115200 cap 8 with 5-byte fallback),
 * cold-boot UM_LOW_ACK retry, UM_NAME_FORMAT, 16-byte UM_JOIN uploads, and
 * UM_STATUS_TEXT / UM_STATUS_ICON v2 diagnostics. No AT commands are sent. */
#ifdef __AVR__
#include <uzebox.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#if DOOM_ADPCM4
extern void DoomWaitHsyncWindow(uint16_t need);
#endif
#else
#include <stddef.h>
#include <stdint.h>
#define PROGMEM
#define memcpy_P memcpy
extern uint16_t GetVsyncCounter(void);
extern void WaitVsync(uint8_t frames);
extern void doom_host_uart_setup(uint8_t fast,uint8_t enable);
extern void doom_host_uart_enable(void);
extern void doom_host_esp_reset(void);
#endif
#include <string.h>
#include "un_uart_avr.h"
#include "un_cancel.h"
#include "DoomUzenet.h"
#include "flash_data/doom_net_compat.h"

/* 115200 bps (UBRR0=30, +0.23% at 28.63636 MHz) leaves >44 us margin against
 * AVR 2-byte RX FIFO overrun across Mode 23's 2-scanline (129 us) render pairs.
 * Capping ESP PA7 tx_batch to 8 bytes (tail=9, reserve=11) lets an entire
 * 18-byte UM_EXCHANGE reply fit in the 32-byte UnUart RX ring without pausing. */
#define DOOM_NET_BAUD 115200UL
#define DOOM_NET_MAX_BATCH 8u
#define DOOM_STATUS_TEXT_MAX 39u

enum {
    NET_OFF,NET_ENTRY,NET_START,NET_IDLE,NET_WAIT,NET_RUN,
    NET_JOIN,NET_NAME,NET_STATUS,NET_ICON,NET_FAILED
};

static uint8_t phase,reply,mask,upload,last_error,last_sub;
static uint8_t baud_state,baud_fallback,session_tail,last_serial_phase,entry_retries;
static uint8_t status_len,status_icon_id,status_has_icon;
/* 48-byte roster buffer: holds 4x12 player names during play, or on failure
 * holds 40-byte status_text (39 chars + NUL) and 8-byte 1-bpp status_icon. */
static char names[4][12];
#define status_text ((char *)&names[0][0])
#define status_icon ((uint8_t *)&names[3][4])
static uint8_t name_seat,name_tried,name_tick;
static uint8_t setup[25];
static uint16_t progress,offset,total;

static const uint8_t config[25] PROGMEM={
    0,0,UM_START,'D','O','O','M','4','N','E','T',
    DOOM_NET_COMPAT_BYTES,0,0,0,0,1,4,0x53,2,0,0};

#ifdef __AVR__
typedef char net_uart_layout[(sizeof(UnUart)==98 && offsetof(UnUart,rx)==46 &&
    offsetof(UnUart,tx)==78 && offsetof(UnUart,serial.phase)==34)?1:-1];
#endif

static __attribute__((noinline)) uint16_t ms17(uint16_t t){return (uint16_t)(t*17u);}

static __attribute__((noinline)) void uart_setup(uint8_t fast,uint8_t enable){
#ifdef __AVR__
    UCSR0B=0;
    PORTD|=_BV(PD1);DDRD|=_BV(PD1);
    UCSR0A=_BV(U2X0);
    UBRR0H=fast?0u:1u;UBRR0L=fast?30u:116u; /* 115469 / 9609 bps at 28.63636 MHz */
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    un_uart.rx_head=un_uart.rx_tail=0;
    if(enable)UCSR0B=_BV(RXEN0)|_BV(TXEN0);
#else
    un_uart.rx_head=un_uart.rx_tail=0;
    doom_host_uart_setup(fast,enable);
#endif
}

static void uart_enable_rxtx(void){
#ifdef __AVR__
    if(!(UCSR0B&_BV(RXEN0))){
        un_uart.rx_head=un_uart.rx_tail=0;
        UCSR0B=_BV(RXEN0)|_BV(TXEN0);
    }
#else
    doom_host_uart_enable();
#endif
}

/* um_uart_flow() holds cli() for ~39 cycles. Under VM23_SCANLINE_HOOK=1,
 * foreground runs between visible scanlines, so skip no-op calls when PA7 is
 * already asserted (the ISR pauses PA7 itself) and keep cli() clear of HSync. */
static __attribute__((noinline)) void uart_flow_safe(void){
#if defined(__AVR__) && DOOM_ADPCM4
    if(un_uart.serial.phase<UM_ENTRY || un_uart.serial.phase>UM_READY)return;
    if(un_uart.serial.ready)return;
    DoomWaitHsyncWindow(120u);
#endif
    um_uart_flow();
}

static void fail_final(void){
    phase=NET_FAILED;
    um_flow(&un_uart.serial,0);
}

static __attribute__((noinline)) void fail(uint8_t err,uint8_t sub){
    last_error=err;last_sub=sub;
    if(err>=3u && phase!=NET_STATUS && phase!=NET_ICON &&
       un_uart.serial.phase==UM_READY && !un_uart.serial.pending){
        status_len=0;status_icon_id=0;status_has_icon=0;
        status_text[0]=0;reply=0;
        phase=NET_STATUS;progress=GetVsyncCounter();
        return;
    }
    fail_final();
}

static __attribute__((noinline)) void begin_entry(uint16_t now){
    uint8_t reuse=um_session_reusable;
    uart_setup(reuse,0u);
    baud_state=reuse?3u:0u;
    uint8_t tail=reuse?(session_tail?session_tail:13u):2u;
    um_reconnect(&un_uart.serial,ms17(now),tail,2u);
    last_serial_phase=un_uart.serial.phase;
    progress=now;
}

void DoomNetBegin(uint8_t limit){
#ifdef __AVR__
    __asm__ __volatile__(".global doom_net_begin\ndoom_net_begin:" ::: "memory");
    UCSR0B=0;
    PORTD&=~_BV(PD3);DDRD&=~_BV(PD3);
#endif
    um_abort(&un_uart.serial);memset(&un_uart,0,sizeof un_uart);
    memcpy_P(setup,config,sizeof setup);
    setup[11]^=DOOM_CHAIN_RECORD;setup[12]^=limit;
    memset(names,0,sizeof names);
    reply=mask=last_error=last_sub=name_tried=0;
    baud_fallback=entry_retries=status_len=status_icon_id=status_has_icon=0;
    phase=NET_ENTRY;
    begin_entry(GetVsyncCounter());
}

static __attribute__((noinline)) void handle_status_reply(const uint8_t *v,uint8_t n){
    if(n<3u || !(v[2]&UM_OK)){fail_final();return;}
    if(phase==NET_STATUS){
        if(n<7u || v[6]!=status_len){fail_final();return;}
        status_icon_id=v[3];
        uint8_t cap=v[5]>DOOM_STATUS_TEXT_MAX?DOOM_STATUS_TEXT_MAX:v[5];
        uint8_t chunk=(uint8_t)(n-7u);
        for(uint8_t i=0;i<chunk && status_len<cap;i++)status_text[status_len++]=(char)v[7u+i];
        status_text[status_len]=0;
        if(!chunk || status_len>=cap){
            if(status_icon_id>=UM_ICON_WAIT && status_icon_id<=UM_ICON_ERROR){
                phase=NET_ICON;progress=GetVsyncCounter();
            }else fail_final();
        }
        return;
    }
    if(n==15u && v[5]==8u && !v[6]){
        memcpy(status_icon,v+7,8u);
        status_has_icon=1u;
    }
    fail_final();
}

uint8_t DoomNetPoll(void){
    uint16_t now=GetVsyncCounter(),ms=ms17(now);
    if(phase==NET_OFF || phase==NET_FAILED)return 0;
    um_poll(&un_uart.serial,ms,7u);
    if(un_uart.serial.phase==UM_FAULT){
        if(phase==NET_ENTRY && baud_state==0u && last_serial_phase==UM_LOW_ACK && entry_retries<5u){
            entry_retries++;
            begin_entry(now);
            return 0;
        }
        fail(phase==NET_ENTRY?1u:2u,last_serial_phase);
        return 0;
    }
    last_serial_phase=un_uart.serial.phase;

    /* Pause PA7 and drain the 9600-baud TX ring + shift register for 2 frames
     * after UN_SET_BAUD_REPLY before switching AVR UBRR0 to 115200. */
    if(phase==NET_ENTRY && baud_state==2u){
        um_flow(&un_uart.serial,0);
        if(un_uart.serial.length || un_uart.tx_head!=un_uart.tx_tail){
            progress=now;
        }else if((uint16_t)(now-progress)>=2u){
            uart_setup(1u,1u);
            baud_state=3u;
            progress=now;
        }
        return 0;
    }

    if(un_uart.serial.phase>=UM_ENTRY && un_uart.serial.phase<=UM_READY)
        uart_enable_rxtx();

    uint8_t budget=32u;
    while(!reply && budget-- && un_uart.rx_tail!=un_uart.rx_head){
        uint8_t n=um_uart_read();
        if(!n)continue;
        uint8_t *v=un_uart.serial.rx.data;
        if(phase==NET_ENTRY && baud_state==1u){
            if(n==6u && v[0]==UN_SET_BAUD_REPLY){
                session_tail=un_uart.serial.tail;
                um_flow(&un_uart.serial,0);
                baud_state=2u;progress=now;
                return 0;
            }
            if(n==3u && v[0]==UN_ERROR && v[1]==UN_SET_BAUD){
                if(!baud_fallback){baud_fallback=1u;baud_state=0u;}
                else fail(1u,v[2]);
                return 0;
            }
            continue;
        }
        if(v[0]!=UM_REPLY)continue;
        if(phase==NET_ENTRY && baud_state==4u){
            if(n==3u && (v[2]&UM_OK)){baud_state=5u;progress=now;}
            else fail(3u,(n>=4u && (v[2]&UM_ERROR))?v[3]:v[2]);
            continue;
        }
        if(phase==NET_STATUS || phase==NET_ICON){
            handle_status_reply(v,n);
            if(phase==NET_FAILED)return 0;
            continue;
        }
        if(v[2]&(UM_ERROR|UM_REPAIR)){
            uint8_t sub=(n>=4u && (v[2]&UM_ERROR) && v[3])?v[3]:0u;
            fail(sub?sub:4u,sub);
            return 0;
        }
        reply=n;
    }
    uart_flow_safe();

    if(un_uart.serial.phase==UM_READY && !un_uart.serial.pending && !un_uart.serial.length){
        if(phase==NET_ENTRY){
            if(baud_state==0u){
                if(um_set_baud_cap(&un_uart.serial,un_uart.request,DOOM_NET_BAUD,
                                   baud_fallback?0u:DOOM_NET_MAX_BATCH)){
                    baud_state=1u;un_uart.serial.since=ms;progress=now;
                }
            }else if(baud_state==3u){
                uint8_t args[2]={UM_NAME_UPPERCASE,' '};
                if(um_uart_request(UM_NAME_FORMAT,args,2u)){
                    baud_state=4u;un_uart.serial.since=ms;progress=now;
                }
            }else if(baud_state==5u){
                if(!um_request(&un_uart.serial,setup,21u)){fail(3u,0u);return 0;}
                phase=NET_START;un_uart.serial.since=ms;progress=now;
            }
        }else if(phase==NET_STATUS){
            uint8_t args[4]={24u,3u,UM_TXT_WAIT_PLAYER|UM_TXT_PREFER_NAME,status_len};
            if(um_uart_request(UM_STATUS_TEXT,args,4u))un_uart.serial.since=ms;
        }else if(phase==NET_ICON){
            uint8_t args[4]={status_icon_id,UM_ICON_1BPP,0u,0u};
            if(um_uart_request(UM_STATUS_ICON,args,4u))un_uart.serial.since=ms;
        }
    }

    if(un_uart.serial.phase==UM_READY){
        if(!un_uart.serial.pending)un_uart.serial.since=ms;
        else if((uint16_t)(ms-un_uart.serial.since)>=250u){
            if(um_retry(&un_uart.serial))un_uart.serial.since=ms;
        }
    }
    if(phase==NET_STATUS || phase==NET_ICON){
        if((uint16_t)(now-progress)>30u)fail_final();
    }else if(phase==NET_ENTRY){
        if((uint16_t)(now-progress)>240u)fail(1u,baud_state);
    }else if((uint16_t)(now-progress)>7200u){
        fail(5u,phase);
    }
    return un_uart.serial.length?0:reply;
}

uint8_t DoomNetConnect(uint8_t *seat,uint16_t *seed){
    DoomNetPoll();
    if(phase==NET_FAILED)return 2;
    if(phase!=NET_START || !reply || un_uart.serial.length)return 0;
    uint8_t *v=un_uart.serial.rx.data;
    if(reply!=10u || !(v[2]&UM_OK) || !v[3] || (v[3]&(v[3]-1u)) ||
       (v[4]&0xf0u) || !(v[4]&1u) || !(v[4]&v[3]) || v[5]!=3u){
        fail(6u,reply);
        return phase==NET_FAILED?2u:0u;
    }
    *seat=0;while(!(v[3]&(1u<<*seat)))++*seat;
    mask=v[4];*seed=(uint16_t)v[6]|((uint16_t)v[7]<<8);
    reply=0;phase=NET_IDLE;progress=GetVsyncCounter();return 1;
}

uint8_t DoomNetMask(void){return mask;}
uint8_t DoomNetJoining(void){return phase==NET_JOIN;}
uint8_t DoomNetFailed(void){return phase==NET_FAILED;}
uint8_t DoomNetError(void){return last_error;}
uint8_t DoomNetErrorSub(void){return last_sub;}
const char *DoomNetStatusText(void){return status_len?status_text:0;}
const uint8_t *DoomNetStatusIcon(void){return status_has_icon?status_icon:0;}
const char *DoomNetName(uint8_t seat){
    return (phase==NET_STATUS || phase==NET_ICON || phase==NET_FAILED)?"":names[seat];
}

static void join_step(void){
    if(un_uart.serial.length)return;
    if(reply){
        const uint8_t *v=un_uart.serial.rx.data;
        if(v[2]&UM_OK){
            if(offset==total){
                DoomNetStateDone();phase=NET_IDLE;reply=0;
                progress=GetVsyncCounter();return;
            }
            if(!upload){
                if(reply!=19u){fail(7u,reply);return;}
                for(uint8_t i=0;i<16u;i++)(void)DoomNetStateByte(offset+i,1u,v[3u+i]);
            }
            offset+=16u;
            if(offset>total)offset=total;
            progress=GetVsyncCounter();
        }else if(v[2]){fail(7u,v[2]);return;}
        reply=0;
    }
    if(un_uart.serial.pending)return;
    /* Reuse the 25-byte setup buffer for 16-byte host uploads (2.7x fewer RTTs). */
    uint8_t n=2u,*v=setup;
    v[2]=UM_JOIN;v[3]=(uint8_t)offset;v[4]=(uint8_t)(offset>>8);
    if(offset==total){v[3]=v[4]=255u;v[5]=(uint8_t)total;v[6]=(uint8_t)(total>>8);n=4u;}
    else if(upload){
        uint8_t count=(uint16_t)(total-offset)>16u?16u:(uint8_t)(total-offset);
        for(uint8_t i=0;i<count;i++)v[5u+i]=DoomNetStateByte(offset+i,0u,0u);
        n=(uint8_t)(n+count);
    }
    (void)um_request(&un_uart.serial,v,n);
}

static void net_drain_tx(void){
#ifdef __AVR__
    /* A UM_EXCHANGE frame is 9-11 wire bytes while un_uart.tx holds 7 bytes.
     * Draining serial.length (~0.35 ms at 115200 bps) pushes the closing 0x7e
     * into the TX ring before doom_render_world() starts so the ESP transmits
     * our input in parallel with rendering instead of waiting 33-60 ms. */
    uint16_t start=GetVsyncCounter();
    while(un_uart.serial.length && un_uart.serial.phase==UM_READY &&
          (uint16_t)(GetVsyncCounter()-start)<2u)
        DoomNetPoll();
#endif
}

static void net_send_next(uint8_t input,uint8_t aux,int8_t pitch){
    uint8_t tick=(uint8_t)GetVsyncCounter();
    if((uint8_t)(tick-name_tick)>=120u){name_tried=0;name_tick=tick;}
    for(name_seat=0;name_seat<4u;name_seat++){
        uint8_t bit=(uint8_t)(1u<<name_seat);
        if((mask&bit) && !(name_tried&bit) && !names[name_seat][0]){
            uint8_t args[2]={name_seat,12u};
            if(um_uart_request(UM_DISPLAY_NAME,args,2u)){
                name_tried|=bit;phase=NET_NAME;net_drain_tx();
            }
            return;
        }
    }
    uint8_t sample[3]={input,aux,(uint8_t)pitch};
    if(um_uart_request(UM_EXCHANGE,sample,3u)){
        phase=NET_WAIT;net_drain_tx();
    }
}

void DoomNetPreSend(uint8_t input,uint8_t aux,int8_t pitch){
    DoomNetPoll();
    if(phase==NET_RUN){reply=0;phase=NET_IDLE;}
    if(phase==NET_IDLE)net_send_next(input,aux,pitch);
}

const uint8_t *DoomNetExchange(uint8_t input,uint8_t aux,int8_t pitch){
    DoomNetPoll();
    if(phase==NET_FAILED || phase==NET_STATUS || phase==NET_ICON)return 0;
    if(phase==NET_RUN){reply=0;phase=NET_IDLE;}
    if(phase==NET_JOIN){join_step();return 0;}
    if(phase==NET_NAME){
        if(!reply || un_uart.serial.length)return 0;
        const uint8_t *v=un_uart.serial.rx.data;
        if(v[2]&UM_OK){
            uint8_t n=v[4];
            if(n>12u || reply!=5u+n || v[3]!=name_seat){fail(8u,n);return 0;}
            for(uint8_t i=0;i<n;i++){
                uint8_t c=v[5u+i];
                names[name_seat][i]=(c>=' ' && c<='Z')?(char)c:' ';
            }
        }
        reply=0;phase=NET_IDLE;
    }
    if(phase==NET_IDLE){
        net_send_next(input,aux,pitch);
        return 0;
    }
    if(phase!=NET_WAIT || !reply || un_uart.serial.length)return 0;
    uint8_t *v=un_uart.serial.rx.data;
    if(v[2]==UM_JOINING && reply==5u && (v[3]==1u || v[3]==2u) &&
       (v[4]&1u) && (v[4]&mask)==mask && !(v[4]&0xf0u)){
        upload=(v[3]==1u);mask=v[4];offset=0;total=DoomNetStateSize();
        memset(names,0,sizeof names);name_tried=0;
        if(!total || total>1536u || (total&15u)){fail(7u,0u);return 0;}
        phase=NET_JOIN;reply=0;progress=GetVsyncCounter();return 0;
    }
    if(!(v[2]&UM_OK) || reply!=15u){fail(9u,reply);return 0;}
    phase=NET_RUN;progress=GetVsyncCounter();return v+3;
}

static uint8_t stop_and_exit_session(uint8_t want_exit){
    UnMinimal *s=&un_uart.serial;
    uint8_t body[2],result=0,frames=0;
    um_session_reusable=0;
    while(s->phase==UM_READY && frames++<210u){
        uart_flow_safe();
        um_poll(s,ms17(GetVsyncCounter()),32u);
        for(uint8_t b=0;b<64u;b++){
            int16_t v=um_cancel_uart_read(&un_uart);
            if(v<0)break;
            if(um_byte(s,(uint8_t)v)==2u)result=s->rx.data[1];
        }
        if(result==2u || (result==1u && !s->length))break;
        if(result!=1u && !s->length && (frames&7u)==1u)um_cancel(s,body);
        WaitVsync(1);
    }
    if(result!=1u || s->length)return 0;
    if(!want_exit){
        um_flow(s,0);
        um_session_reusable=1u;
        um_abort(s);
        return 1u;
    }
    /* Send UN_EXIT (0x03, CRC 0x09) keeping PA7 asserted (READY) so the ESP
     * restores 9600 baud and exits PA7 cleanly without resetting Wi-Fi/TLS. */
    static const uint8_t exit_frame[4] PROGMEM={UN_DELIM,UN_EXIT,0x09u,UN_DELIM};
    s->rx.data[0]=0;
    for(uint8_t i=0;i<4u;i++){
        uint8_t byte;
#ifdef __AVR__
        byte=pgm_read_byte(&exit_frame[i]);
#else
        byte=exit_frame[i];
#endif
        while(!um_write(byte))WaitVsync(1);
    }
    uint8_t ack=0;
    for(uint8_t f=0;f<20u;f++){
        uart_flow_safe();
        for(uint8_t b=0;b<32u;b++){
            int16_t v=um_cancel_uart_read(&un_uart);
            if(v<0)break;
            (void)um_byte(s,(uint8_t)v);
            if(s->rx.data[0]==0x83u && !s->rx.count)ack=1u;
        }
        if(ack)break;
        WaitVsync(1);
    }
    if(ack)WaitVsync(2); /* Let ESP finish un_exit_locked() and switch to 9600. */
    um_flow(s,0);
    um_abort(s);
    return ack;
}

void SerialLink_Stop(void){
    if(phase==NET_OFF)return;
    /* Chainloaded builds flash the launcher next (wiping BSS/um_session_reusable),
     * so always UN_EXIT back to 9600 instead of leaving ESP parked at 115200. */
#if DOOM_CHAINLOAD
    uint8_t want_exit=1u;
#else
    uint8_t want_exit=(baud_state<3u);
#endif
    uint8_t clean=stop_and_exit_session(want_exit);
#ifdef __AVR__
    UCSR0B=0;
#else
    doom_host_uart_setup(0u,0u);
#endif
    if(!clean){
        um_session_reusable=0;
        um_abort(&un_uart.serial);
#ifdef __AVR__
        PORTD&=~_BV(PD3);DDRD|=_BV(PD3);WaitVsync(2);DDRD&=~_BV(PD3);
#else
        doom_host_esp_reset();
#endif
    }
    phase=NET_OFF;
}
