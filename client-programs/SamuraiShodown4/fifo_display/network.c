#include <uzebox.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "game.h"
#include "network.h"
#include "un_cancel.h"
#include "network_compat.h"
#include "network_layout.h"
#ifndef SFA2_ASM_NETWORK
#define SFA2_ASM_NETWORK 0
#endif
#if !SFA2_ASM_NETWORK
#include "network_accept.inc"
#else
void NetworkAccept(uint8_t n);
#endif
#if SFA2_ROLLBACK
#include "bus.h"
#endif
SfaNetwork network;
uint8_t game_net_hold;
#if SAMSHO4_BUILD
/* Foreground publishes the request. The blanking ISR owns READY and PA7. */
volatile uint8_t network_pause_rx;
#endif
void AudioRefill(void);
typedef char network_ring_layout[(offsetof(UnUart,rx_head)==42 &&
    offsetof(UnUart,rx_tail)==43 && offsetof(UnUart,tx_head)==44 &&
    offsetof(UnUart,tx_tail)==45 && offsetof(UnUart,rx)==46 &&
    offsetof(UnUart,tx)==78 && offsetof(UnUart,serial.ready)==35 &&
    offsetof(UnUart,serial.reserve)==37 && UM_ENTRY==5 && UM_READY==6 && UM_UART_RX_SIZE==32 && UM_UART_TX_SIZE==8)?1:-1];
typedef char network_asm_layout[(offsetof(SfaNetwork,phase)==NS_PHASE &&
    offsetof(SfaNetwork,count)==NS_COUNT && offsetof(SfaNetwork,error)==NS_ERROR &&
    offsetof(SfaNetwork,seat)==NS_SEAT && offsetof(UnUart,request)==NU_REQUEST &&
    UMP_WAIT==NP_WAIT && UMP_ROOM==NP_ROOM && UMP_RUN==NP_RUN && UMP_FAILED==NP_FAILED &&
    NET_NAME==NP_NAME && NET_NAME_READY==NP_NAME_READY && NET_CHECK==NP_CHECK &&
    NET_RECHECK==NP_RECHECK && NET_FENCE==NP_FENCE &&
    offsetof(UnUart,serial.tx)==NU_TX && offsetof(UnUart,serial.since)==NU_SINCE &&
    offsetof(UnUart,serial.phase)==NU_PHASE && offsetof(UnUart,serial.pending)==NU_PENDING &&
    offsetof(UnUart,serial.length)==NU_LENGTH && UMP_ENTER==1 && UMP_CONNECT==2 &&
    NET_NEXT==10 && UM_ENTRY==5 && UM_READY==6 && UM_FAULT==7 &&
    (BTN_START|BTN_SELECT)==12)?1:-1];
#if SFA2_ROLLBACK
typedef char network_rollback_asm_layout[(offsetof(SfaNetwork,frame)==NS_FRAME &&
    offsetof(SfaNetwork,resume)==NS_RESUME && offsetof(Game,round_delay)==GAME_ROUND_DELAY &&
    NET_SETTLE==NP_SETTLE && NET_REPAIR==NP_REPAIR && NET_REPLAY==NP_REPLAY &&
    NET_REPLAY_RUN==NP_REPLAY_RUN && UM_REPLY==0xb1 && UM_OK==0x80 && UM_REPAIR==0x20 && UM_ERROR==0x10)?1:-1];
#endif
/* Identical compiled rules/assets only. Room zero uses server matchmaking.
 * No addresses, certificates, UDP packets or discovery policy in the AVR. */
static const uint8_t config[25] PROGMEM={
#if SAMSHO4_BUILD
    0,0,UM_START,'S','S','4','N','E','T','0','1',
#else
    0,0,UM_START,'S','F','A','2','N','E','T','1',
#endif
    SFA2_NET_COMPAT_BYTES,0,0,0,0,1,2,0xc2,UM_AUTO_DELAY|4,
#if SFA2_ROLLBACK
    4,
#else
    0,
#endif
    0};
static uint16_t Now(void){return GetVsyncCounter()*17;}
uint8_t NetworkRequest(uint8_t phase,uint8_t bytes){
    if(!um_request(&un_uart.serial,un_uart.request,bytes))return 0;
    network.phase=phase;return 1;
}
void NetworkBegin(uint8_t setup[25]){
    UCSR0B=0;
#if SAMSHO4_BUILD
    network_pause_rx=0;
#endif
    network.phase=UMP_ENTER; /* Stops physical input capture before borrowing. */
    memset(&un_uart,0,sizeof un_uart);
    memcpy_P(setup,config,sizeof config);
    UCSR0A=(1<<U2X0);UBRR0H=0;UBRR0L=30;
    UCSR0C=(1<<UCSZ01)|(1<<UCSZ00);
    network.count=network.error=0;
#if SFA2_ROLLBACK
    network.frame=0; /* resume is written by every accepted REPAIR notice. */
#endif
    um_reconnect(&un_uart.serial,Now(),13,2);un_uart.serial.tx=setup;
}
#if !SFA2_ASM_NETWORK
void NetworkPoll(void){
    if(!network.phase)return;
    if(game_net_hold && (ReadJoypad(0)&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT)){
#if SAMSHO4_BUILD
        network_pause_rx=1;
#else
        um_flow(&un_uart.serial,0);
#endif
        network.phase=UMP_FAILED;return;
    }
    uint16_t now=Now();
    um_poll(&un_uart.serial,now,7);
    if(un_uart.serial.phase==UM_FAULT)network.phase=UMP_FAILED;
    if(un_uart.serial.phase==UM_READY){
        if(network.phase==UMP_ENTER){
            um_request(&un_uart.serial,un_uart.serial.tx,21);network.phase=UMP_CONNECT;
        }else if(network.phase==NET_NEXT)NetworkNext();
        else if(network.phase==NET_RECHECK)NetworkRequest(NET_CHECK,4);
        if(!un_uart.serial.pending)un_uart.serial.since=now;
        else if((uint16_t)(now-un_uart.serial.since)>=250){
            um_retry(&un_uart.serial);un_uart.serial.since=now;
        }
    }
    if(un_uart.serial.phase>=UM_ENTRY && un_uart.serial.phase<=UM_READY)
        UCSR0B=(1<<RXEN0)|(1<<TXEN0);
    uint8_t budget=32;
    /* One outstanding request owns the receive buffer. Once accepted, leave
     * its data untouched until the caller consumes it and sends another. */
    while(network.phase!=UMP_FAILED &&
          (network.phase==UMP_ENTER||un_uart.serial.pending) &&
          budget-- && un_uart.rx_tail!=un_uart.rx_head){
        uint8_t n=um_uart_read();if(!n)continue;
        NetworkAccept(n);
    }
#if !SAMSHO4_BUILD
    um_uart_flow();
#endif
}
#endif
#if SFA2_ROLLBACK
#if !SFA2_ASM_NETWORK
void GameRollbackTransfer(uint16_t address,void *data,uint8_t bytes,uint8_t restore){
    /* Bound SPI ownership to short bursts; scanout retains its normal height. */
    uint8_t *p=data;
    while(bytes){
        uint8_t n=bytes>32?32:bytes;
        if(restore)AudioRead(0x3f0000UL+address,p,n);
        else AudioWrite(63,address,p,n);
        bytes-=n;address+=n;p+=n;
    }
}
void NetworkStep(const uint8_t *pads){
    uint16_t a=pads[0]|(uint16_t)pads[1]<<8,b=pads[2]|(uint16_t)pads[3]<<8;
    GameRollbackClearEvents();GameRollbackState(network.frame,0);
    AudioRefill();
    game_net_hold=128|((a|b)>>12);
    GameTickPair(a&0xfff,b&0xfff);
    if(game.round_delay==1&&(game_net_hold&2))game.round_delay=2;
    network.frame++;
}
#endif
static void NetworkTransaction(uint8_t phase,uint8_t op){
    while(un_uart.serial.length&&network.phase!=UMP_FAILED)NetworkPoll();
    if(network.phase==UMP_FAILED)return;
    uint8_t bytes=0;
    /* A timed-out request may still be encoding its retry: only reuse the
     * request buffer after length reaches zero. */
    if(op==UM_BURST){
        un_uart.request[3]=UM_BURST_REPLAY;un_uart.request[4]=4;un_uart.request[5]=16;bytes=3;
    }else if(op==UM_BURST_ACK){un_uart.request[3]=network.frame;bytes=1;}
    un_uart.request[2]=op;
    if(!NetworkRequest(phase,bytes)){network.phase=UMP_FAILED;return;}
    do{NetworkPoll();AudioRefill();}while(network.phase==phase);
}
void NetworkRepair(void){
    uint8_t end=network.frame;
    network.frame=un_uart.serial.rx.data[3];GameRollbackState(network.frame,1);
    {
        NetworkTransaction(NET_REPLAY,UM_BURST);
        uint8_t count=un_uart.serial.rx.data[4];
        /* Two two-byte seats and a four-tick window fit in one burst. */
        if(network.phase!=NET_REPLAY_RUN || count!=(uint8_t)(end-network.frame)){
            network.phase=UMP_FAILED;return;
        }
        /* Borrow the decoded reply until every tick and snapshot is saved.
         * NetworkStep services audio, but never parses another UART record. */
        const uint8_t *pads=un_uart.serial.rx.data+5;
        do{NetworkStep(pads);pads+=4;}while(--count);
        NetworkTransaction(NET_REPLAY,UM_BURST_ACK);
        if(network.phase!=NET_REPLAY_DONE){network.phase=UMP_FAILED;return;}
    }
    network.phase=UMP_RUN;
    if(network.resume==UMP_WAIT){GameRollbackClearEvents();network.phase=NET_NEXT;NetworkNext();}
}
void NetworkSettle(void){
    do{
        NetworkTransaction(NET_SETTLE,UM_SETTLE);
        if(network.phase==NET_REPAIR)NetworkRepair();
    }while(network.phase==UMP_RUN);
    if(network.phase==NET_SETTLED)network.phase=UMP_RUN;
}
#endif
void NetworkFence(uint8_t op,uint8_t label){
    if(network.phase!=UMP_RUN && network.phase!=UMP_ROOM)return;
    uint8_t previous=network.phase;
    while(un_uart.serial.length && network.phase!=UMP_FAILED)NetworkPoll();
    if(network.phase==UMP_FAILED)return;
    un_uart.request[2]=op;un_uart.request[3]=label;
    NetworkRequest(NET_FENCE,op==UM_BARRIER);
    do{WaitVsync(1);NetworkPoll();AudioRefill();}
    while(network.phase!=UMP_FAILED && (network.phase==NET_FENCE || un_uart.serial.length));
    if(network.phase!=UMP_FAILED)network.phase=previous;
}
uint8_t NetworkNext(void){
    if(network.phase!=UMP_RUN&&network.phase!=UMP_ROOM&&network.phase!=NET_NEXT)return 0;
    if(un_uart.serial.pending||un_uart.serial.length)return 0;
    uint8_t *p=un_uart.request;
    if(network.phase==UMP_RUN && !(++network.count&63)){
#if SFA2_ROLLBACK
        NetworkSettle();if(network.phase==UMP_FAILED)return 0;
        GameRollbackClearEvents();
#endif
        uint32_t hash=GameNetworkState(0);
        p[2]=UM_CHECK;memcpy(p+3,&hash,4);return NetworkRequest(NET_CHECK,4);
    }
    uint16_t buttons=GameController(ReadJoypad(0))&0x0fff;
    buttons|=(uint16_t)AudioNetHold()<<12;
    p[2]=UM_EXCHANGE;memcpy(p+3,&buttons,2);return NetworkRequest(UMP_WAIT,2);
}
void NetworkClose(void){
    /* Reuse this game's decoder and request scratch during shutdown instead
     * of retaining the generic pump's second byte-reader and stack buffer. */
    uint8_t result=0,frames=0;
#if SAMSHO4_BUILD
    /* Allow the peer to reply to the shutdown request. */
    network_pause_rx=0;
#endif
    while(un_uart.serial.phase==UM_READY && frames++<210){
        /* READY only encodes TX; the entry timer is inactive during close. */
#if !SAMSHO4_BUILD
        um_uart_flow();
#endif
        um_poll(&un_uart.serial,0,32);
        uint8_t budget=64;
        while(budget-- && un_uart.rx_tail!=un_uart.rx_head)
            if(um_uart_read()==2)result=un_uart.serial.rx.data[1];
        if(result==2 || (result==1 && !un_uart.serial.length))break;
        if(result!=1 && !un_uart.serial.length && (frames&7)==1)
            um_cancel(&un_uart.serial,un_uart.request);
        WaitVsync(1);
    }
#if SAMSHO4_BUILD
    UCSR0B=0; /* Stop the blanking UART service before forcing PA7 low. */
#endif
    um_flow(&un_uart.serial,0);
    um_session_reusable=result==1 && !un_uart.serial.length;
    UCSR0B=0;um_abort(&un_uart.serial);
    if(um_session_reusable)goto closed;
    /* GPIO0 must be released before resetting the ESP into saved AT/TCP mode. */
    PORTD&=~(1<<PD3);DDRD|=(1<<PD3);
    WaitVsync(2);DDRD&=~(1<<PD3);
closed:
    network.phase=UMP_OFF;game_net_hold=0;
}
