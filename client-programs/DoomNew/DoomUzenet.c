/* Four-slot lockstep with host snapshots at bot-replacement boundaries. */
#include <uzebox.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "un_uart_avr.h"
#include "un_cancel.h"
#include "DoomUzenet.h"
#include "flash_data/doom_net_compat.h"
enum { NET_OFF,NET_ENTRY,NET_START,NET_IDLE,NET_WAIT,NET_RUN,NET_JOIN,NET_NAME,NET_FAILED };
static uint8_t phase,reply,mask,upload,last_error;
static char names[4][12];
static uint8_t name_seat,name_tried,name_tick;
static uint8_t setup[25];
static uint16_t progress,offset,total;
static const uint8_t config[25] PROGMEM={
    0,0,UM_START,'D','O','O','M','4','N','E','T',
    DOOM_NET_COMPAT_BYTES,0,0,0,0,1,4,0x53,2,0,0};
typedef char net_uart_layout[(sizeof(UnUart)==98 && offsetof(UnUart,rx)==46 &&
    offsetof(UnUart,tx)==78 && offsetof(UnUart,serial.phase)==34)?1:-1];
static void fail(uint8_t err){last_error=err;phase=NET_FAILED;um_flow(&un_uart.serial,0);}
/* Enter binary PA7 session at 9600, switch live baud via UN_SET_BAUD (0x09)
 * to 115200 without touching saved UART_DEF/Wi-Fi/TLS settings, and leave
 * un_uart.serial in UM_READY at 115200. */
static bool game_baud(void){
    UCSR0A=_BV(U2X0);UBRR0H=1;UBRR0L=116; /* 372: 9600 at 28.63636 MHz. */
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    UCSR0B=_BV(RXEN0)|_BV(TXEN0);
    uint16_t start=GetVsyncCounter(),sent=0;
    uint8_t step=0;
    um_start(&un_uart.serial,start*17u,13,2);
    while((uint16_t)(GetVsyncCounter()-start)<240u){
        uint16_t t=GetVsyncCounter()*17u;
        um_uart_flow();
        um_poll(&un_uart.serial,t,7);
        if(un_uart.serial.phase==UM_FAULT)return false;
        while(un_uart.rx_tail!=un_uart.rx_head){
            uint8_t n=um_uart_read();
            if(n && step==1u){
                if(n==6u && un_uart.serial.rx.data[0]==UN_SET_BAUD_REPLY){
                    um_flow(&un_uart.serial,0);
                    WaitVsync(2);
                    UCSR0B=0;UBRR0H=0;UBRR0L=30;
                    un_uart.rx_tail=un_uart.rx_head;
                    UCSR0B=_BV(RXEN0)|_BV(TXEN0);
                    return true;
                }
                return false;
            }
        }
        um_uart_flow();
        if(step==0u && un_uart.serial.phase==UM_READY && !un_uart.serial.length){
            if(um_set_baud(&un_uart.serial,un_uart.request,115200UL)){step=1u;sent=t;}
        }else if(step==1u && un_uart.serial.pending && (uint16_t)(t-sent)>=250u){
            if(um_retry(&un_uart.serial))sent=t;
        }
        WaitVsync(1);
    }
    return false;
}

void DoomNetBegin(uint8_t limit){
    __asm__ __volatile__(".global doom_net_begin\ndoom_net_begin:" ::: "memory");
    UCSR0B=0;um_abort(&un_uart.serial);memset(&un_uart,0,sizeof un_uart);
    memcpy_P(setup,config,sizeof setup);
    setup[11]^=DOOM_CHAIN_RECORD;setup[12]^=limit;
    PORTD&=~_BV(PD3);DDRD&=~_BV(PD3);
    memset(names,0,sizeof names);name_tried=0;
    reply=mask=last_error=0;progress=GetVsyncCounter();phase=NET_ENTRY;
    if(um_session_reusable){
        UCSR0A=_BV(U2X0);UBRR0H=0;UBRR0L=30;UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
        um_reconnect(&un_uart.serial,progress*17u,13,2);
    }else if(!game_baud()){fail(1);return;}
}
uint8_t DoomNetPoll(void){
    uint16_t now=GetVsyncCounter();
    if(phase==NET_OFF || phase==NET_FAILED)return 0;
    um_poll(&un_uart.serial,now*17u,7);
    if(un_uart.serial.phase==UM_FAULT){fail(2);return 0;}
    if(un_uart.serial.phase>=UM_ENTRY && un_uart.serial.phase<=UM_READY)
        UCSR0B=_BV(RXEN0)|_BV(TXEN0);
    if(phase==NET_ENTRY && un_uart.serial.phase==UM_READY){
        if(!um_request(&un_uart.serial,setup,21)){fail(3);return 0;}
        phase=NET_START;un_uart.serial.since=now*17u;
    }
    uint8_t budget=32;
    while(!reply && budget-- && un_uart.rx_tail!=un_uart.rx_head){
        uint8_t n=um_uart_read();
        if(n && un_uart.serial.rx.data[0]==UM_REPLY){
            reply=n;
            if(un_uart.serial.rx.data[2]&(UM_ERROR|UM_REPAIR)){
                uint8_t code=(n>=4 && (un_uart.serial.rx.data[2]&UM_ERROR) && un_uart.serial.rx.data[3])?un_uart.serial.rx.data[3]:4;
                fail(code);
            }
        }
    }
    um_uart_flow();
    if(un_uart.serial.pending && (uint16_t)(now*17u-un_uart.serial.since)>=250u){
        if(um_retry(&un_uart.serial))un_uart.serial.since=now*17u;
    }
    if((uint16_t)(now-progress)>7200u)fail(5);
    return un_uart.serial.length?0:reply;
}
uint8_t DoomNetConnect(uint8_t *seat,uint16_t *seed){
    DoomNetPoll();
    if(phase==NET_FAILED)return 2;
    if(phase!=NET_START || !reply || un_uart.serial.length)return 0;
    uint8_t *v=un_uart.serial.rx.data;
    if(reply!=10 || !(v[2]&UM_OK) || !v[3] || (v[3]&(v[3]-1u)) ||
       (v[4]&0xf0u) || !(v[4]&1u) || !(v[4]&v[3]) || v[5]!=3){fail(6);return 2;}
    *seat=0;while(!(v[3]&(1u<<*seat)))++*seat;
    mask=v[4];*seed=(uint16_t)v[6]|((uint16_t)v[7]<<8);
    reply=0;phase=NET_IDLE;progress=GetVsyncCounter();return 1;
}
uint8_t DoomNetMask(void){return mask;}
uint8_t DoomNetJoining(void){return phase==NET_JOIN;}
uint8_t DoomNetFailed(void){return phase==NET_FAILED;}
uint8_t DoomNetError(void){return last_error;}
const char *DoomNetName(uint8_t seat){return names[seat];}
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
                if(reply!=19){fail(7);return;}
                for(uint8_t i=0;i<16;i++)(void)DoomNetStateByte(offset+i,1,v[3+i]);
            }
            offset+=upload?6:16;
            if(offset>total)offset=total;
            progress=GetVsyncCounter();
        }else if(v[2]){fail(7);return;}
        reply=0;
    }
    if(un_uart.serial.pending)return;
    uint8_t n=2,*v=un_uart.request;
    v[2]=UM_JOIN;v[3]=(uint8_t)offset;v[4]=(uint8_t)(offset>>8);
    if(offset==total){v[3]=v[4]=255;v[5]=(uint8_t)total;v[6]=(uint8_t)(total>>8);n=4;}
    else if(upload){
        uint8_t count=total-offset>6?6:(uint8_t)(total-offset);
        for(uint8_t i=0;i<count;i++)v[5+i]=DoomNetStateByte(offset+i,0,0);
        n+=count;
    }
    (void)um_request(&un_uart.serial,v,n);
}
const uint8_t *DoomNetExchange(uint8_t input,uint8_t aux,int8_t pitch){
    DoomNetPoll();
    if(phase==NET_FAILED)return 0;
    if(phase==NET_RUN){reply=0;phase=NET_IDLE;}
    if(phase==NET_JOIN){join_step();return 0;}
    if(phase==NET_NAME){
        if(!reply || un_uart.serial.length)return 0;
        const uint8_t *v=un_uart.serial.rx.data;
        if(v[2]&UM_OK){
            uint8_t n=v[4];
            if(n>12 || reply!=5+n || v[3]!=name_seat){fail(8);return 0;}
            for(uint8_t i=0;i<n;i++){
                uint8_t c=v[5+i];
                if(c>='a' && c<='z')c-='a'-'A';
                names[name_seat][i]=(c>=' ' && c<='Z')?c:' ';
            }
        }
        reply=0;phase=NET_IDLE;
    }
    if(phase==NET_IDLE){
        uint8_t tick=GetVsyncCounter();
        if((uint8_t)(tick-name_tick)>=120){name_tried=0;name_tick=tick;}
        for(name_seat=0;name_seat<4;name_seat++){
            uint8_t bit=1u<<name_seat;
            if((mask&bit) && !(name_tried&bit) && !names[name_seat][0]){
                uint8_t args[2]={name_seat,12};
                if(um_uart_request(UM_DISPLAY_NAME,args,2)){name_tried|=bit;phase=NET_NAME;}
                return 0;
            }
        }
        uint8_t sample[3]={input,aux,(uint8_t)pitch};
        if(um_uart_request(UM_EXCHANGE,sample,3))phase=NET_WAIT;
        return 0;
    }
    if(phase!=NET_WAIT || !reply || un_uart.serial.length)return 0;
    uint8_t *v=un_uart.serial.rx.data;
    if(v[2]==UM_JOINING && reply==5 && (v[3]==1 || v[3]==2) &&
       (v[4]&1u) && (v[4]&mask)==mask && !(v[4]&0xf0u)){
        upload=v[3]==1;mask=v[4];offset=0;total=DoomNetStateSize();
        memset(names,0,sizeof names);name_tried=0;
        if(!total || total>1536 || (total&15)){fail(7);return 0;}
        phase=NET_JOIN;reply=0;progress=GetVsyncCounter();return 0;
    }
    if(!(v[2]&UM_OK) || reply!=15){fail(9);return 0;}
    phase=NET_RUN;progress=GetVsyncCounter();return v+3;
}
void SerialLink_Stop(void){
    if(UM_CANCEL_UART(&un_uart)){UCSR0B=0;phase=NET_OFF;return;}
    UCSR0B=0;um_abort(&un_uart.serial);phase=NET_OFF;
    PORTD&=~_BV(PD3);DDRD|=_BV(PD3);WaitVsync(2);DDRD&=~_BV(PD3);
}
