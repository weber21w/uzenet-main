/* Independent game state over the existing reliable UART-v4 message service.
 * No EXCHANGE grant or remote input gates local input sampling or physics. */
#include <string.h>
#include <uzebox.h>
#include <spiram.h>
#include <avr/io.h>
#include <util/atomic.h>
#include "Uzenet.h"
#include "Controls.h"
#include "un_minimal.h"
#include "un_cancel.h"
#ifndef WL_HOST_TEST
#include "un_pa7.h"
#include "uzenet_boot_client.h"
#else
void UnPa7Release(void);
#endif
#include "data/network_compat.h"
static struct {
    UnMinimal serial;
    uint8_t body[25],phase,error,op,count,mask,reply,arena;
    uint8_t tx_size,tx_at,tx_open,rx_size,rx_at,rx_source,read_next,turn,finish,leave;
    uint16_t sent,retry,cycle,quiet;
    uint32_t seed;
} net;
static uint16_t now(void){
    uint16_t fields;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){fields=GetVsyncCounter();}
    return fields*17u;
}
uint8_t um_write(uint8_t b){return UartSendChar(b)==0;}
static void fail(uint8_t error){net.error=error;net.phase=QN_FAILED;um_flow(&net.serial,0);}
static void request(uint8_t op,uint8_t n){
    net.body[2]=op;
    if(!um_request(&net.serial,net.body,n)){fail(23);return;}
    net.op=op;net.sent=net.retry=now();
}
void Uzenet_Init(void){UnPa7Release();net.phase=QN_OFF;UCSR0B=0;}
#ifndef WL_HOST_TEST
uint8_t UzenetPlatformCancelled(void){
    return (Controls_Buttons(0)&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT);
}
#endif
void Uzenet_Begin(uint8_t count,uint8_t arena){
    memset(&net,0,sizeof net);
    if(count<1 || count>2 || arena>1){fail(24);return;}
    net.count=count;net.arena=arena;net.phase=QN_ENTER;
    UCSR0B=0;UnPa7Release();PORTA|=_BV(PA6);DDRA|=_BV(PA6);
#ifndef WL_HOST_TEST
    if(!um_session_reusable){
        /* Restore the provisioned 9600 boot contract, then change UART_CUR
         * only. Persistent Wi-Fi, Room configuration and UART_DEF are owned
         * by UNTool and are never changed by this cartridge. */
        PORTD&=(uint8_t)~_BV(PD3);DDRD|=_BV(PD3);WaitVsync(2);DDRD&=(uint8_t)~_BV(PD3);
        UzenetBootOpenDefault();
        uint8_t result=UzenetBootWaitForLink(900);
        if(result){fail(40+result);return;}
        result=UzenetBootSetCurrentBaud(115200UL,12,180);
        if(result){fail(40+result);return;}
    }
#endif
    InitUartRxBuffer();InitUartTxBuffer();
    UCSR0A=_BV(U2X0);UBRR0H=0;UBRR0L=30;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);UCSR0B=_BV(RXEN0)|_BV(TXEN0);
    PORTD|=_BV(PD3);DDRD&=(uint8_t)~_BV(PD3);
    um_reconnect(&net.serial,now(),13,2);
}
static void start(void){
    memcpy(net.body+3,"WARLORD2",8);
    uint32_t compat=WL_NETWORK_COMPAT ^ (net.arena?0x9e3779b9UL:0);
    memcpy(net.body+11,&compat,4);memset(net.body+15,0,4);
    net.body[19]=net.count;net.body[20]=4;
    net.body[21]=UM_DEFER|2;net.body[22]=0;net.body[23]=0;
    request(UM_START,21);net.phase=QN_MATCH;
}
uint8_t *Uzenet_Workspace(void){return net.body;}
void Uzenet_TxWrite(uint8_t offset,const void *data,uint8_t n){
    if((uint16_t)offset+n>128){fail(24);return;}
    SpiRamWriteFrom(0,QN_TX_BASE+offset,(void*)data,n);
}
void Uzenet_RxRead(uint8_t offset,void *data,uint8_t n){
    if((uint16_t)offset+n>net.rx_size){fail(24);return;}
    SpiRamReadInto(0,QN_RX_BASE+offset,data,n);
}
static void receive_chunk(uint8_t n){
    uint8_t *v=net.serial.rx.data;
    if(n==3){
        if(net.read_next && net.rx_at!=net.rx_size){fail(24);return;}
        net.read_next=net.rx_size=net.rx_at=0;return;
    }
    uint8_t bytes=n-8;
    if(n<9 || !v[3] || (v[3]&net.mask) || (v[3]&0xf0) ||
        (v[4]&net.mask)!=net.mask || (v[4]&v[3]) || (v[4]&0xf0) || v[5]!=QN_CHANNEL || !v[6] || v[6]>128 ||
        bytes>14 || (uint16_t)v[7]+bytes>v[6]){fail(24);return;}
    if(!net.read_next){net.rx_size=v[6];net.rx_source=v[3];net.rx_at=0;}
    if(net.rx_size!=v[6] || net.rx_source!=v[3] || v[7]!=net.rx_at){fail(24);return;}
    SpiRamWriteFrom(0,QN_RX_BASE+net.rx_at,v+8,bytes);net.rx_at+=bytes;
    net.read_next=1;
    if(net.rx_at==net.rx_size)WarlordsNetReceive(net.rx_source,net.rx_size);
}
static void accept(uint8_t n){
    uint8_t *v=net.serial.rx.data;
    if(n<3 || v[0]!=UM_REPLY){fail(24);return;}
    if((v[2]&UM_ERROR) && net.op==UM_START && n==4 && v[3]==3){net.op=0;net.retry=now();return;}
    if(v[2]&(UM_ERROR|UM_REPAIR)){fail(n==4?v[3]:24);return;}
    uint8_t status=v[2]&(uint8_t)~UM_OOB;
    if(status!=0 && status!=UM_OK){fail(24);return;}
    if(net.op==UM_START){
        if(n!=10 || status!=UM_OK){fail(24);return;}
        uint8_t bits=0;for(uint8_t m=v[3];m;m>>=1)bits+=m&1;
        if(v[4]!=15 || v[5]!=2 || !v[3] || (v[3]&0xf0) || bits!=net.count){fail(24);return;}
        net.mask=v[3];memcpy(&net.seed,v+6,4);net.phase=QN_ROOM;
    }else if(net.op==UM_CHAT_READ || net.op==UM_CHAT_NEXT){
        receive_chunk(n);net.turn=0;
    }else if(net.op==UM_CHAT_BEGIN){
        if(n!=3){fail(24);return;}
        if(status==UM_OK)net.tx_open=1;
        net.turn=1;
    }else if(net.op==UM_CHAT_WRITE){
        if(n!=3 || status!=UM_OK){fail(24);return;}
        uint8_t chunk=net.tx_size-net.tx_at;if(chunk>18)chunk=18;net.tx_at+=chunk;
        if(net.tx_at==net.tx_size){net.tx_size=net.tx_at=net.tx_open=0;if(net.finish==2)net.finish=3;}
        net.turn=1;
    }else if(net.op==UM_CHAT_STATUS){
        if(n!=4 || status!=UM_OK || v[3]>2){fail(24);return;}
        if(net.finish==3 && net.leave){
            if(v[3])net.quiet=0;
            else if(!net.quiet)net.quiet=now()|1;
            else if((int16_t)(now()-net.quiet)>=3000)net.phase=QN_FINISHED;
        }
        net.turn=1;
    }else fail(24);
}
void Uzenet_Seal(void){if(net.phase==QN_PLAY && !net.finish)net.finish=1;}
void Uzenet_Resume(void){if(net.phase==QN_PLAY){net.finish=net.leave=0;net.quiet=0;}}
void Uzenet_Finish(void){if(net.phase==QN_PLAY){net.leave=1;Uzenet_Seal();}}
void Uzenet_Play(void){if(net.phase==QN_ROOM){net.phase=QN_PLAY;net.cycle=now()-34u;}}
static void service(void){
    if(net.read_next){request(UM_CHAT_NEXT,0);return;}
    if(net.turn){request(UM_CHAT_READ,0);return;}
    if(net.finish==3){request(UM_CHAT_STATUS,0);return;}
    if(!net.tx_size){
        if((uint16_t)(now()-net.cycle)<34)return;
        net.cycle=now();net.tx_size=WarlordsNetBuild();if(net.finish==1)net.finish=2;
        if(net.tx_size>128){fail(24);return;}
        if(!net.tx_size){net.turn=1;return;}
    }
    if(!net.tx_open){
        net.body[3]=15&~net.mask;net.body[4]=QN_CHANNEL;net.body[5]=net.tx_size;
        request(UM_CHAT_BEGIN,3);
    }else{
        uint8_t n=net.tx_size-net.tx_at;if(n>18)n=18;
        SpiRamReadInto(0,QN_TX_BASE+net.tx_at,net.body+3,n);request(UM_CHAT_WRITE,n);
    }
}
void Uzenet_Poll(void){
    if(net.phase==QN_OFF || net.phase==QN_FINISHED || net.phase==QN_FAILED)return;
    if(uart_rx_faults){fail(21);return;}
    if(net.phase==QN_ROOM){um_flow(&net.serial,0);return;}
    um_flow(&net.serial,(uint8_t)(UART_RX_BUFFER_SIZE-1-UartUnreadCount()));
    uint16_t t=now();
    if(net.serial.phase!=UM_PULSE || (uint16_t)(t-net.serial.since)>=50)um_poll(&net.serial,t,32);
    if(net.serial.phase==UM_FAULT){fail(21);return;}
    if(!net.reply)for(uint8_t budget=64;budget--;){
        int16_t b=UartReadChar();if(b<0)break;
        uint8_t n=um_byte(&net.serial,b);if(n){net.reply=n;break;}
    }
    if(net.serial.phase==UM_FAULT){fail(21);return;}
    if(net.reply && !net.serial.length){uint8_t n=net.reply;net.reply=0;accept(n);return;}
    if(net.phase==QN_ENTER && net.serial.phase==UM_READY){start();return;}
    if(net.phase==QN_MATCH && !net.op && (uint16_t)(t-net.retry)>=250){start();return;}
    if(net.serial.pending){
        if(net.phase==QN_PLAY && (uint16_t)(t-net.sent)>=10000){fail(22);return;}
        if((uint16_t)(t-net.retry)>=250 && um_retry(&net.serial))net.retry=t;
    }else if(!net.serial.length && net.phase==QN_PLAY)service();
}
uint8_t Uzenet_Phase(void){return net.phase;}
uint8_t Uzenet_Error(void){return net.error;}
uint8_t Uzenet_LocalMask(void){return net.mask;}
uint32_t Uzenet_Seed(void){return net.seed;}
void Uzenet_Close(void){
    if(net.phase==QN_OFF)return;
    if(!UM_CANCEL_KERNEL(&net.serial,UART_RX_BUFFER_SIZE-1)){
        um_abort(&net.serial);PORTD&=(uint8_t)~_BV(PD3);DDRD|=_BV(PD3);WaitVsync(2);DDRD&=(uint8_t)~_BV(PD3);
    }
    UCSR0B=0;InitUartRxBuffer();InitUartTxBuffer();net.phase=QN_OFF;
}
