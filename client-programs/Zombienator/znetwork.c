#include "Zombienator.h"
#include "znetwork.h"
#include "zsnapshot.h"
#include "zinput.h"
#include "un_uart_avr.h"
#include "un_cancel.h"
#include <avr/interrupt.h>
ZNetwork znet;
volatile uint8_t znet_window;
static uint8_t znet_saved_ubrr;
static uint8_t znet_baud_fb;
static uint8_t znet_need_baud;
static uint8_t znet_has_status;
static uint8_t znet_no_status;
typedef char uart_layout[(offsetof(UnUart,rx_head)==42&&offsetof(UnUart,rx)==46&&offsetof(UnUart,tx)==78)?1:-1];
/* Generated build fingerprint prevents mismatched rules and assets matching. */
#include "data/network_compat.h"
#define ZNET_UBRR_9600   0u
#define ZNET_UBRR_149148 23u
#define ZNET_UBRR_115200 30u
#define ZNET_STATUS_COLS 20u
#define ZNET_STATUS_ROWS 2u
#define ZNET_STATUS_MAX  41u
static const uint8_t setup[25] PROGMEM={0,0,UM_START,
    'Z','O','M','B','N','E','T','1',Z_COMPAT_BYTES,
    0,0,0,0,1,4,0x62,0,0,0};
/* Status text borrows unused bytes of world beyond setup[25] while connecting
 * or displaying the disconnect screen, costing zero static SRAM. */
static char *status_buf(void){return (char *)&world+32u;}
static uint16_t __attribute__((noinline)) now(void){return GetVsyncCounter()*17u;}
static void __attribute__((noinline)) fail(uint8_t error){znet.error=error;znet.phase=ZN_FAILED;}
static void __attribute__((noinline)) znet_tx_idle(void){
    /* Hold PD1 (AVR TX) idle-high before disabling USART0 so the ESP never
     * sees a low break during PA7 entry or baud switch. */
    PORTD|=_BV(PD1);DDRD|=_BV(PD1);UCSR0B=0;
}
static void __attribute__((noinline)) znet_uart_cfg(uint8_t ubrr,uint8_t enable_rxtx){
    znet_tx_idle();
    UCSR0A=_BV(U2X0);
    UBRR0H=(uint8_t)!ubrr;
    UBRR0L=ubrr?ubrr:116u;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    un_uart.rx_head=un_uart.rx_tail=un_uart.tx_head=un_uart.tx_tail=0;
    if(enable_rxtx)UCSR0B=_BV(RXEN0)|_BV(TXEN0);
}
static void __attribute__((noinline)) znet_start_cold(void){
    znet_uart_cfg(ZNET_UBRR_9600,0u);
    um_start(&un_uart.serial,now(),13,2);
}
static void __attribute__((noinline)) znet_wait_return(void){
    Print(1,13,PSTR("START TO RETURN"));
    for(uint8_t w=0;w<2u;w++)
        while((!!(ZMenuButtons()&(BTN_START|BTN_SELECT)))!=w)WaitVsync(1);
}
static void __attribute__((noinline)) znet_print_status(void){
    const char *s=status_buf();
    Fill(0,10,22,2,13);
    for(uint8_t y=10;y<12u && *s;y++){
        const char *p=s;
        while(*p && *p!='\n')p++;
        uint8_t len=(uint8_t)(p-s);
        uint8_t x=len<22u?(uint8_t)((22u-len)>>1):0u;
        while(s<p){
            uint8_t c=(uint8_t)*s++;
            if(c>='a' && c<='z')c=(uint8_t)(c-32u);
            if(x<22u && c>=32u && c<=93u)PrintChar(x,y,c);
            x++;
        }
        if(*s=='\n')s++;
    }
}
static uint8_t __attribute__((noinline)) pump(void){
    if((ZMenuButtons()&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT)){fail(20);return 0;}
    if(un_uart.serial.phase==UM_FAULT){fail(21);return 0;}
    /* The renderer closes readiness before active video. Only foreground in
     * the safe window may reopen it or advance PA7 entry handshakes. */
    if(znet_window){
        uint16_t t=now();
        /* VSync time is quantized and polling moves within the blank interval.
         * Two nominal 17 ms ticks can be less than the required 30 ms on wire.
         * Hold the entry pulse for three ticks, comfortably inside 30..90 ms. */
        if(un_uart.serial.phase!=UM_PULSE || (uint16_t)(t-un_uart.serial.since)>=50)
            um_poll(&un_uart.serial,t,7);
        /* PA7 readiness is updated in the blanking ISR. Disabling interrupts
         * around flow control here delays sync edges and corrupts video. */
    }
    if(un_uart.serial.phase>=UM_ENTRY && un_uart.serial.phase<=UM_READY)
        UCSR0B=_BV(RXEN0)|_BV(TXEN0);
    if(un_uart.serial.phase==UM_FAULT){fail(21);return 0;}
    return 1;
}
/* Shared bounded reply waiter: mode 0 = UM_REPLY + fail on timeout,
 * mode 1 = any reply (UN_SET_BAUD), mode 2 = quiet UM_REPLY (UM_STATUS_TEXT). */
static uint8_t __attribute__((noinline)) wait_reply(uint16_t limit,uint8_t mode){
    uint16_t since=now(),retry=since;uint8_t length=0;
    while(mode==2u || znet.phase!=ZN_FAILED){
        if(mode==2u){
            if(un_uart.serial.phase!=UM_READY)break;
            if(znet_window)um_poll(&un_uart.serial,now(),7);
        }else if(!pump())break;
        if(!length){
            uint8_t n=um_uart_read();
            if(n && (mode==1u || un_uart.serial.rx.data[0]==UM_REPLY))length=n;
        }
        if(length && (mode==1u || !un_uart.serial.length))return length;
        uint16_t t=now();
        if((uint16_t)(t-since)>=limit){
            if(!mode)fail(22);
            else{un_uart.serial.pending=0;un_uart.serial.length=0;}
            break;
        }
        if(!length&&un_uart.serial.pending&&(uint16_t)(t-retry)>=250u){um_retry(&un_uart.serial);retry=t;}
    }
    return 0;
}
static uint8_t response(uint16_t limit){return wait_reply(limit,0u);}
static uint8_t request(uint8_t op,const uint8_t *args,uint8_t n){
    znet.op=op;
    if(!um_uart_request(op,args,n)){fail(23);return 0;}
    uint8_t count=response(10000);
    if(count && (un_uart.serial.rx.data[2]&UM_ERROR)){fail(un_uart.serial.rx.data[3]);return 0;}
    return count;
}
static uint8_t ok(uint8_t n,uint8_t expected){
    if(n!=expected || (un_uart.serial.rx.data[2]&(UM_OK|UM_ERROR|UM_REPAIR))!=UM_OK){fail(24);return 0;}
    return 1;
}
static uint8_t __attribute__((noinline)) znet_negotiate_baud(void){
    for(uint8_t attempt=0;attempt<2u;attempt++){
        znet_baud_fb=attempt;
        if(!um_set_baud_cap(&un_uart.serial,un_uart.request,
                            attempt?115200UL:149148UL,attempt?0u:12u)){fail(23);return 0;}
        uint8_t n=wait_reply(attempt?2000u:750u,1u);
        uint8_t *v=un_uart.serial.rx.data;
        if(n==6u && v[0]==UN_SET_BAUD_REPLY){
            /* Disable RXEN0 before releasing PA7 so ZNetworkUartBlank cannot
             * reopen PA7 or read framing errors during the baud switch. */
            znet_tx_idle();
            um_flow(&un_uart.serial,0);
            WaitVsync(2);
            znet_uart_cfg(attempt?ZNET_UBRR_115200:ZNET_UBRR_149148,1u);
            znet_need_baud=0;
            return 1;
        }
        if(znet.phase==ZN_FAILED)return 0;
        if(attempt || (n && (v[0]!=UN_ERROR || v[1]!=UN_SET_BAUD))){
            fail(n?24:22);return 0;
        }
    }
    return 0;
}
static uint8_t __attribute__((noinline)) znet_fetch_status(void){
    if(znet_no_status || znet_need_baud || un_uart.serial.phase!=UM_READY)return 0;
    un_uart.serial.pending=0;un_uart.serial.length=0;
    while(um_uart_read()){}
    char *buf=status_buf();
    uint8_t off=0;
    for(uint8_t chunks=4u;chunks--;){
        uint8_t args[4]={ZNET_STATUS_COLS,ZNET_STATUS_ROWS,
                         (uint8_t)(UM_TXT_WAIT_PLAYER|UM_TXT_PREFER_NAME|UM_TXT_SHOW_CODE),off};
        if(!um_uart_request(UM_STATUS_TEXT,args,4u))return 0;
        uint8_t len=wait_reply(800u,2u);
        uint8_t *v=un_uart.serial.rx.data;
        if(!len)return 0;
        if(!(v[2]&UM_OK) || len<7u || v[6]!=off){znet_no_status=1;return 0;}
        uint8_t total=v[5];
        if(total>ZNET_STATUS_MAX)total=ZNET_STATUS_MAX;
        uint8_t chunk=(uint8_t)(len-7u);
        if(chunk>(uint8_t)(total-off))chunk=(uint8_t)(total-off);
        memcpy(buf+off,v+7u,chunk);
        off=(uint8_t)(off+chunk);
        buf[off]=0;
        if(!chunk || off>=total){
            znet_has_status=(uint8_t)(buf[0]!=0);
            return znet_has_status;
        }
    }
    return 0;
}
static const char znet_err_tbl[] PROGMEM =
    "\x14" "CANCELLED\0"
    "\x15" "NO UZENET\0"
    "\x16" "TIMED OUT\0"
    "\x1E" "UPDATE FW\0"
    "\x20" "DESYNC\0"
    "\0";
void ZNetworkBegin(void){
    uint8_t ubrr=um_session_reusable?znet_saved_ubrr:0u;
    memset(&znet,0,sizeof znet);znet.phase=ZN_ENTRY;
    znet_has_status=0;znet_no_status=0;znet_baud_fb=0;znet_need_baud=1;
    memset(&un_uart,0,sizeof un_uart);
    if(ubrr==ZNET_UBRR_149148 || ubrr==ZNET_UBRR_115200){
        znet_uart_cfg(ubrr,1u);
        znet_baud_fb=(uint8_t)(ubrr==ZNET_UBRR_115200);
        znet_need_baud=0;
        um_reconnect(&un_uart.serial,now(),13,2);
    }else{
        um_session_reusable=0;
        znet_start_cold();
    }
}
void ZNetworkClose(void){
    if(!znet_need_baud && UM_CANCEL_UART(&un_uart)){
        znet_saved_ubrr=znet_baud_fb?ZNET_UBRR_115200:ZNET_UBRR_149148;
        znet_tx_idle();
    }else{
        znet_saved_ubrr=0;
        znet_tx_idle();
        um_abort(&un_uart.serial);
        PORTD&=~_BV(PD3);DDRD|=_BV(PD3);WaitVsync(2);DDRD&=~_BV(PD3);
    }
    z_online=z_replay=0;
}
/* Stable debugger boundary after each local simulation step. */
__attribute__((noinline)) void ZNetworkStepDone(void){asm volatile("" ::: "memory");}
static uint8_t __attribute__((noinline)) znet_bit(uint8_t i){
    uint8_t b=1u;
    while(i--)b=(uint8_t)(b<<1);
    return b;
}
/* Independent owner records: no shared input timeline or fixed roster. */
static __attribute__((noinline)) void stream(uint8_t start){
    if(!znet.reply){uint8_t n=um_uart_read();if(n)znet.reply=n;}
    uint16_t t=now();
    if(znet.reply&&!un_uart.serial.length){
        uint8_t n=znet.reply,*v=un_uart.serial.rx.data;znet.reply=0;
        if(!znet.inflight||v[0]!=UM_REPLY){fail(24);return;}
        if(v[2]&UM_ERROR){fail(v[3]);return;}
        if(v[9]>2||n!=(uint8_t)(10+6*v[9])||v[3]!=znet_bit(znet.seat)||!v[4]||v[4]>15||
           !(v[4]&v[3])||v[5]>3||!(v[4]&znet_bit(v[5]))||v[6]>1){fail(24);return;}
        if(znet.writing&&(v[2]&UM_OK)){ZAuthoritySent();znet.sent++;}
        uint16_t epoch;memcpy(&epoch,v+7,2);ZAuthorityRoster(v[4],v[5],epoch);
        const uint8_t *record=v+10;
        for(uint8_t left=v[9];left;left--,record+=6){
            uint32_t packet;memcpy(&packet,record+2,4);
            if(record[1]!=ZAuthorityKey(packet)||!ZAuthorityReceive(record[0],packet)){fail(32);return;}
        }
        znet.received+=v[9];znet.rx_frame+=v[9];
        if(v[6]&&znet.phase==ZN_BARRIER){znet.phase=ZN_PLAY;ZPresentationBegin();}
        znet.last_rx=t;znet.inflight=0;
    }
    if((uint16_t)(t-znet.last_rx)>5000){fail(22);return;}
    if(znet.inflight){
        if((uint16_t)(t-znet.retry_at)>=250&&!un_uart.serial.length){um_retry(&un_uart.serial);znet.retry_at=t;}
        return;
    }
    if(start&&znet.phase==ZN_BARRIER){
        uint8_t args[3]={1,znet.epoch,znet.epoch>>8};
        (void)request(UM_LOBBY,args,3);return;
    }
    uint16_t field=GetVsyncCounter();if(field==znet.last_send)return;
    uint8_t args[8]={UM_BURST_LIVE,2,12};znet.writing=znet.phase==ZN_PLAY;
    if(znet.writing){znet.sending=ZAuthorityPacket();args[3]=ZAuthorityKey(znet.sending);memcpy(args+4,&znet.sending,4);}
    znet.op=UM_BURST;
    if(!um_uart_request(znet.op,args,znet.writing?8:3)){fail(23);return;}
    znet.last_send=field;znet.inflight=1;znet.retry_at=t;
}
void ZNetworkGame(void){
    ZInputBegin(1);
    ZTextScreen();
    if(!z_storage_ready){
        Print(1,10,PSTR("SPI RAM REQUIRED"));
        znet_wait_return();
        return;
    }
    Print(1,10,PSTR("CONNECTING"));
    ZNetworkBegin();znet.players=4;
    uint8_t last_sphase=0,retries=0;
    while(znet.phase!=ZN_FAILED && un_uart.serial.phase!=UM_READY){
        if(!pump()){
            if(znet.error==21u && znet_need_baud && last_sphase==UM_LOW_ACK && retries<5u){
                retries++;znet.phase=ZN_ENTRY;znet.error=0;
                znet_start_cold();
                continue;
            }
            break;
        }
        last_sphase=un_uart.serial.phase;
        (void)um_uart_read();
    }
    if(znet.phase==ZN_FAILED || (znet_need_baud && !znet_negotiate_baud()))goto done;
    uint8_t *v=un_uart.serial.rx.data;
    if(!ok(request(UM_SERVICE_INFO,0,0),8)||v[3]<5){fail(30);goto done;}
    znet.phase=ZN_START;
    uint16_t starting=now();
    uint8_t n;
    for(;;){
        memcpy_P(&world,setup,sizeof setup);
        if(!um_request(&un_uart.serial,(uint8_t*)&world,21)){fail(23);goto done;}
        n=response(30000);
        if(!n)goto done;
        if(!(v[2]&UM_ERROR))break;
        /* UE_NOT_READY: PA7 entry can precede saved Room TLS startup.
         * The rejected START created no match; retry with a fresh tag.
         * Other errors must remain visible instead of becoming format errors. */
        if(n!=4 || v[3]!=3){fail(n==4?v[3]:24);goto done;}
        if((uint16_t)(now()-starting)>=30000){fail(22);goto done;}
        if(znet_fetch_status())znet_print_status();
        uint16_t retry_at=now();
        while((uint16_t)(now()-retry_at)<250){
            if(!pump())goto done;
            (void)um_uart_read();
        }
    }
    if(!ok(n,10)||!v[3]||(v[3]&(v[3]-1))||!(v[4]&v[3])||v[4]>15||v[5]!=2){fail(24);goto done;}
    znet.seat=0;for(uint8_t m=v[3];!(m&1u);m>>=1)znet.seat++;
    uint32_t seed;memcpy(&seed,v+6,4);
    z_online=1;ZBegin(2,seed^(0x9e3779b9UL*(znet.seat+1)));ZAuthorityBegin();
    znet.phase=ZN_BARRIER;znet.last_step=GetVsyncCounter();znet.last_send=znet.last_step-1;
    znet.last_rx=znet.retry_at=now();
    ZTextScreen();Print(5,6,PSTR("UZENET"));Print(1,10,PSTR("PLAYERS"));
    Print(1,12,PSTR("WAIT OR PRESS START"));
    uint8_t released=0;
    while(znet.phase!=ZN_FAILED){
        if(!pump())break;
        stream(released==2);
        if(released==2&&!znet.inflight)released=0;
        uint16_t field=GetVsyncCounter();
        if(field!=znet.last_step){
            znet.last_step=field;
            if(znet.phase==ZN_PLAY){
                ZOnlineStep(ZSampleInput(0,0));znet.frame++;ZNetworkStepDone();ZPresent();
            }else{
                uint8_t count=0;for(uint8_t m=znet.active;m;m>>=1)count+=(uint8_t)(m&1u);
                PrintByte(10,10,count,true);Print(12,10,PSTR("OF 4"));
                uint16_t buttons=ZMenuButtons();if(!(buttons&BTN_START)&&released!=2)released=1;
                if(released==1&&(buttons&BTN_START))released=2;
            }
        }
    }

done:
    znet_has_status=0;
    if(znet.error!=20u)(void)znet_fetch_status();
    ZNetworkClose();
    ZTextScreen();
    if(!znet_has_status){
        const char *p=znet_err_tbl;
        for(uint8_t code;(code=pgm_read_byte(p++))!=0u;){
            char *dst=status_buf();
            while((*dst++=(char)pgm_read_byte(p++))!=0){}
            if(code==znet.error){znet_has_status=1;break;}
        }
    }
    if(znet_has_status)znet_print_status();
    else{Print(4,10,PSTR("ERROR"));PrintByte(13,10,znet.error,true);}
    znet_wait_return();
    znet.phase=ZN_OFF;
}
