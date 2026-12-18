#include "Zombienator.h"
#include "znetwork.h"
#include "zsnapshot.h"
#include "zinput.h"
#include "un_uart_avr.h"
#include "un_cancel.h"
#include <avr/interrupt.h>
ZNetwork znet;
volatile uint8_t znet_window;
typedef char uart_layout[(offsetof(UnUart,rx_head)==42&&offsetof(UnUart,rx)==46&&offsetof(UnUart,tx)==78)?1:-1];
/* Generated build fingerprint prevents mismatched rules and assets matching. */
#include "data/network_compat.h"
static const uint8_t setup[25] PROGMEM={0,0,UM_START,
    'Z','O','M','B','N','E','T','1',Z_COMPAT_BYTES,
    0,0,0,0,1,4,0x62,0,0,0};
static uint16_t now(void){return GetVsyncCounter()*17u;}
static void fail(uint8_t error){znet.error=error;znet.phase=ZN_FAILED;}
static uint8_t pump(void){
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
/* Returns a validated reply without letting another record overwrite it.
 * Wait for a retry's encoder too before callers reuse request/START storage. */
static uint8_t response(uint16_t limit){
    uint16_t since=now(),retry=since;uint8_t length=0;
    while(znet.phase!=ZN_FAILED){
        if(!pump())break;
        if(!length){
            uint8_t n=um_uart_read();
            if(n && un_uart.serial.rx.data[0]==UM_REPLY)length=n;
        }
        if(length&&!un_uart.serial.length)return length;
        uint16_t t=now();
        if((uint16_t)(t-since)>=limit){fail(22);break;}
        if(!length&&un_uart.serial.pending&&(uint16_t)(t-retry)>=250){um_retry(&un_uart.serial);retry=t;}
    }
    return 0;
}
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
void ZNetworkBegin(void){
    memset(&znet,0,sizeof znet);znet.phase=ZN_ENTRY;
    UCSR0B=0;memset(&un_uart,0,sizeof un_uart);
    UCSR0A=_BV(U2X0);UBRR0H=0;UBRR0L=30;UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    um_reconnect(&un_uart.serial,now(),13,2);
}
void ZNetworkClose(void){
    if(UM_CANCEL_UART(&un_uart)){UCSR0B=0;z_online=z_replay=0;return;}
    UCSR0B=0;um_abort(&un_uart.serial);
    PORTD&=~_BV(PD3);DDRD|=_BV(PD3);WaitVsync(2);DDRD&=~_BV(PD3);
    z_online=z_replay=0;
}
/* Stable debugger boundary after each local simulation step. */
__attribute__((noinline)) void ZNetworkStepDone(void){asm volatile("" ::: "memory");}
/* Independent owner records: no shared input timeline or fixed roster. */
static __attribute__((noinline)) void stream(uint8_t start){
    if(!znet.reply){uint8_t n=um_uart_read();if(n)znet.reply=n;}
    uint16_t t=now();
    if(znet.reply&&!un_uart.serial.length){
        uint8_t n=znet.reply,*v=un_uart.serial.rx.data;znet.reply=0;
        if(!znet.inflight||v[0]!=UM_REPLY){fail(24);return;}
        if(v[2]&UM_ERROR){fail(v[3]);return;}
        if(v[9]>2||n!=(uint8_t)(10+6*v[9])||v[3]!=(1<<znet.seat)||!v[4]||v[4]>15||
           !(v[4]&v[3])||v[5]>3||!(v[4]&(1<<v[5]))||v[6]>1){fail(24);return;}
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
        Print(1,10,PSTR("SPI RAM/SD REQUIRED"));
        Print(1,12,PSTR("START TO RETURN"));
        while(ZMenuButtons()&(BTN_START|BTN_SELECT))WaitVsync(1);
        while(!(ZMenuButtons()&(BTN_START|BTN_SELECT)))WaitVsync(1);
        return;
    }
    Print(1,10,PSTR("CONNECTING"));
    ZNetworkBegin();znet.players=4;
    while(znet.phase!=ZN_FAILED && un_uart.serial.phase!=UM_READY){
        pump();uint8_t n=um_uart_read();(void)n;
    }
    if(znet.phase==ZN_FAILED)goto done;
    uint8_t info=request(UM_SERVICE_INFO,0,0);
    if(!ok(info,8)||un_uart.serial.rx.data[3]<5){fail(30);goto done;}
    znet.phase=ZN_START;
    uint16_t starting=now();
    uint8_t n;uint8_t *v=un_uart.serial.rx.data;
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
        uint16_t retry_at=now();
        while((uint16_t)(now()-retry_at)<250){
            if(!pump())goto done;
            (void)um_uart_read();
        }
    }
    if(!ok(n,10)||!v[3]||(v[3]&(v[3]-1))||!(v[4]&v[3])||v[4]>15||v[5]!=2){fail(24);goto done;}
    znet.seat=0;while(!(v[3]&(1<<znet.seat)))znet.seat++;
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
                uint8_t count=0;for(uint8_t i=0;i<4;i++)if(znet.active&(1<<i))count++;
                PrintByte(10,10,count,true);Print(12,10,PSTR("OF 4"));
                uint16_t buttons=ZMenuButtons();if(!(buttons&BTN_START)&&released!=2)released=1;
                if(released==1&&(buttons&BTN_START))released=2;
            }
        }
    }

done:
    ZNetworkClose();
    ZTextScreen();
    Print(1,10,PSTR("CONNECTION ENDED"));PrintByte(18,11,znet.error,true);
    Print(1,12,PSTR("START TO RETURN"));
    while(ZMenuButtons()&(BTN_START|BTN_SELECT))WaitVsync(1);
    while(!(ZMenuButtons()&(BTN_START|BTN_SELECT)))WaitVsync(1);
    znet.phase=ZN_OFF;
}
