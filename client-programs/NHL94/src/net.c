/* MegaBomber-style Ready-start with four fixed two-byte input seats.
 * Inputs are never resampled on a retry. No predicted frames or CPU takeover
 * of a disconnected human: a missing confirmed frame stalls simulation. */
#include <uzebox.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <string.h>
#include "net/un_minimal.h"
#include "coproc/un_coproc_boot.h"
#include "coproc/link.h"
#include "net.h"
#include "package.h"
static UnMinimal serial;
static uint8_t body[25],answer[26],answer_bytes,operation;
static uint16_t sent_at;
static uint8_t net_open;
static volatile uint8_t lobby_wait,lobby_armed,lobby_down,lobby_edge;
volatile uint8_t nhl_net_error,nhl_net_mask,nhl_net_local;
volatile uint16_t nhl_net_checks;
uint32_t nhl_check_hash[4];
static uint32_t accepted_frames;

static uint16_t now(void){uint16_t a,b;do{a=nhl_fields;b=nhl_fields;}while(a!=b);return a*17u;}
void um_drive(uint8_t low){PORTA&=(uint8_t)~_BV(PA7);if(low)DDRA|=_BV(PA7);else DDRA&=(uint8_t)~_BV(PA7);}
uint8_t um_pin(void){return !!(PINA&_BV(PA7));}
uint8_t um_write(uint8_t b){
    return NhlTrySendByte(b);
}
void un_put(uint8_t b){NhlSendByte(b);}
uint8_t NhlNetBusy(void){return serial.rx.count||serial.rx.flags&2;}
void NhlNetByte(uint8_t b){
    uint8_t n=um_byte(&serial,b);
    if(n&&(serial.rx.data[0]==UM_REPLY||serial.rx.data[0]==UN_SET_BAUD_REPLY)){
        if(answer_bytes){nhl_net_error=51;return;}
        memcpy(answer,serial.rx.data,n);answer_bytes=n;
    }
}
void NhlNetPoll(void){
    if(!net_open||nhl_net_error)return;
    if(lobby_wait){
        uint8_t down=!!(ReadJoypad(0)&8);
        if(!down)lobby_armed=1;
        if(down&&!lobby_down&&lobby_armed)lobby_edge=1;
        lobby_down=down;
    }
    extern volatile uint8_t nhl_rx_head,nhl_rx_tail;
    uint8_t used=(nhl_rx_head-nhl_rx_tail)&127;
    uint8_t phase=serial.phase;
    um_flow(&serial,127-used);um_poll(&serial,now(),54);
    for(uint8_t budget=96;budget--;){int16_t b=NhlReceiveByte();if(b<0)break;NhlNetByte((uint8_t)b);}
    if(serial.phase==UM_FAULT){nhl_net_error=80+phase;return;}
    if(serial.pending&&!serial.length&&(uint16_t)(now()-sent_at)>=250){um_retry(&serial);sent_at=now();}
    um_poll(&serial,now(),54);
}
static uint8_t submit(uint8_t op,uint8_t n){
    if(serial.pending||serial.length||answer_bytes)return 0;
    body[2]=op;operation=op;
    if(!um_request(&serial,body,n))return 0;
    sent_at=now();um_poll(&serial,now(),54);
    /* Live submit runs in the field callback. Complete this bounded packet
     * now instead of stretching its bytes over several video fields. */
    if(nhl_running)NhlNetFlush();return 1;
}
/* The UART carries two protocols. Finish a framed network transmission before
 * a binary coprocessor command can start; um_poll itself is nonblocking. */
void NhlNetFlush(void){while(serial.length&&!nhl_net_error)um_poll(&serial,now(),54);}
static uint8_t transaction(uint8_t op,uint8_t n){
    uint16_t started=nhl_fields;
    while((serial.pending||serial.length||answer_bytes)&&!nhl_net_error)NhlWaitFields(1);
    if(!submit(op,n)){nhl_net_error=53;return 0;}
    while(!answer_bytes&&!nhl_net_error){if((uint16_t)(nhl_fields-started)>7200){nhl_net_error=54;break;}NhlWaitFields(1);}
    if(nhl_net_error)return 0;
    while(serial.length)NhlWaitFields(1);
    uint8_t length=answer_bytes;answer_bytes=0;
    if(length<3||answer[0]!=UM_REPLY||answer[2]&UM_ERROR){nhl_net_error=55;return 0;}
    return length;
}
uint8_t NhlNetStart(uint32_t *seed){
    extern volatile uint8_t video_ready;
    nhl_online=0;video_ready=0;net_open=1;ucp_boot_release_pins();ucp_boot_set_uart(185,0);
    /* A fresh PA7 entry must not race boot text or a previous AT transaction.
     * Reset is open-drain; no saved UART/Wi-Fi/certificate settings change. */
    PORTD&=(uint8_t)~_BV(PD3);DDRD|=_BV(PD3);NhlWaitFields(2);DDRD&=(uint8_t)~_BV(PD3);
    uint16_t drained=nhl_fields;
    while((uint16_t)(nhl_fields-drained)<180)while(NhlReceiveByte()>=0){}
    uint16_t started=nhl_fields;um_start(&serial,now(),3,2);
    while(serial.phase!=UM_READY&&!nhl_net_error){if((uint16_t)(nhl_fields-started)>240){nhl_net_error=56;break;}NhlNetPoll();}
    if(nhl_net_error)return 0;
    nhl_online=1;
    /* Cap each ESP worker batch at one byte. The silent HSYNC hook drains it
     * into a 128-byte ring even while the SPI raster occupies the AVR. */
    uint8_t baud[7]={UN_SET_BAUD,0,0,0,0,1,0};uint32_t rate=1789772UL;memcpy(baud+1,&rate,4);
    for(uint8_t i=0;i<6;i++)baud[6]=un_crc8(baud[6],baud[i]);
    serial.tx=baud;serial.length=7;serial.pos=0;serial.pending=3;sent_at=now();
    while(!answer_bytes&&!nhl_net_error)NhlWaitFields(1);
    if(answer_bytes!=6||answer[0]!=UN_SET_BAUD_REPLY||answer[5]!=1){nhl_net_error=57;return 0;}
    answer_bytes=0;um_flow(&serial,0);NhlWaitFields(2);
    uint8_t saved=SREG;cli();ucp_boot_set_uart(1,1);SREG=saved;
    /* Separate identity/compatibility keeps NHL94 out of MegaBomber rooms. */
    memcpy(body+3,"NH94UZ02",8);uint32_t compat=NHL_COMPAT;memcpy(body+11,&compat,4);memcpy(body+15,"FOUR",4);
    body[19]=1;body[20]=4;body[21]=0x70|2;body[22]=2;body[23]=0;
    if(transaction(UM_START,21)!=3)return 0;
    uint16_t epoch=0;uint8_t action=0,have_seed=0;
    lobby_wait=1;lobby_armed=lobby_edge=0;lobby_down=1;
    for(;;){
        body[3]=action;body[4]=epoch;body[5]=epoch>>8;action=0;
        uint8_t n=transaction(UM_LOBBY,3);if(!n)return 0;
        if(n==10||n==14){
            if(!answer[3]||answer[3]>15||answer[4]||(answer[5]!=0&&answer[5]!=2)||
               (answer[6]&~answer[3])||!answer[9]||(answer[9]&(answer[9]-1))||!(answer[9]&answer[3])){nhl_net_error=58;return 0;}
            nhl_net_mask=answer[3];nhl_net_local=answer[9];epoch=answer[7]|((uint16_t)answer[8]<<8);
            if(answer[5]==2){if(n==14){memcpy(seed,answer+10,4);have_seed=1;}lobby_wait=0;break;}
            NhlLobby(nhl_net_mask,answer[6]);
            if(lobby_edge){lobby_edge=0;action=2;}
        }else if(n!=3){nhl_net_error=59;return 0;}
        NhlWaitFields(6);
    }
    if(!have_seed){
        if(transaction(UM_POLL,0)!=10||answer[3]!=nhl_net_local||answer[4]!=nhl_net_mask||answer[5]!=2){nhl_net_error=60;return 0;}
        memcpy(seed,answer+6,4);
    }
    if(!*seed)*seed=1;return 1;
}
uint8_t NhlNetBarrier(void){body[3]=1;return transaction(UM_BARRIER,1)==3;}
uint8_t NhlNetFrame(uint16_t local_pad,uint8_t pads[8]){
    if(nhl_net_error){nhl_error=nhl_net_error;return 0;}
    if(answer_bytes){
        uint8_t n=answer_bytes;answer_bytes=0;
        if(answer[0]!=UM_REPLY||answer[2]!=UM_OK){nhl_net_error=61;return 0;}
        if(operation==UM_CHECK){
            if(n!=3){nhl_net_error=62;return 0;}
            submit(UM_CHECK_STATUS,0);return 0;
        }
        if(operation==UM_CHECK_STATUS){
            if(n!=14){nhl_net_error=63;return 0;}
            if((answer[3]&2)||answer[13]){nhl_net_error=64;return 0;}
            nhl_net_checks++;
            body[3]=local_pad;body[4]=local_pad>>8;submit(UM_EXCHANGE,2);return 0;
        }
        if(operation!=UM_EXCHANGE||n!=11){nhl_net_error=65;return 0;}
        memcpy(pads,answer+3,8);
        uint32_t tick=accepted_frames;
        if(tick&&tick%120==0){
            uint32_t frame=(uint32_t)tick-1,hash;
            memcpy(&hash,nhl_snapshot[nhl_latest]+68,4);
            nhl_check_hash[(tick/120-1)&3]=hash;
            memcpy(body+3,&frame,4);memcpy(body+7,&hash,4);submit(UM_CHECK,8);
        }else if(!serial.pending&&!serial.length){body[3]=local_pad;body[4]=local_pad>>8;submit(UM_EXCHANGE,2);}
        accepted_frames++;return 1;
    }
    if(!serial.pending&&!serial.length){body[3]=local_pad;body[4]=local_pad>>8;submit(UM_EXCHANGE,2);}
    return 0;
}
uint8_t NhlNetQuiescent(void){return !serial.pending&&!serial.length&&!NhlNetBusy();}
