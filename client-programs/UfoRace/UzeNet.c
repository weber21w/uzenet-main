#include "UzeNet.h"
#if WITH_UZENET
#include <avr/io.h>
#include "NetworkWorkspace.h"
#include "vendor/uzenet/un_cancel.h"
#include "network_compat.h"

/* UART-v4 profile 8: independent car owners and generic 14-byte snapshots.
 * Room gates setup/racing/intermission; no shared input timeline or JOIN gate. */
enum { NET_OFF, NET_RESET, NET_BOOT, NET_CONNECT, NET_LOBBY, NET_MATCH, NET_ROOM, NET_PLAY };
typedef struct {
    UnMinimal serial;
    uint8_t request[25];
    uint16_t since, requested, frame, seed, epoch;
    uint8_t state, error, local, mask, ready, vote, op, started, held, phase;
} UzeNetRuntime;
typedef char UzeNetRuntimeFitsWorkspace[sizeof(UzeNetRuntime)<=NETWORK_WORKSPACE_SIZE?1:-1];
#define net (*(UzeNetRuntime *)(void *)Network_workspace.bytes)
static const uint8_t setup[25] PROGMEM={
    0,0,UM_START,'U','F','O','R','A','C','E','2',
    UFORACE_NET_COMPAT_BYTES,0,0,0,0,1,4,0x21,0,0,0
};
static uint16_t Now(void){return (uint16_t)(GetVsyncCounter()*17U);}
static uint8_t FreeRx(void){return UART_RX_BUFFER_SIZE-1U-UartUnreadCount();}
uint8_t um_write(uint8_t b){return UartSendChar(b)==0;}
static void ReleaseFlow(void){DDRA&=(uint8_t)~_BV(PA7);PORTA&=(uint8_t)~_BV(PA7);}
static void ResetEsp(void){
    ReleaseFlow();UCSR0B=0;PORTD&=(uint8_t)~_BV(PD3);DDRD|=_BV(PD3);um_session_reusable=0;
}
static void Fail(UzeNetError error){if(!net.error)net.error=error;um_flow(&net.serial,0);}
static void BeginTransport(void){
    um_reconnect(&net.serial,Now(),7,2);net.state=NET_CONNECT;net.since=Now();
}
void UzeNet_Start(void){
    if((DDRD&_BV(PD3)) && !(PORTD&_BV(PD3)))um_session_reusable=0;
    UCSR0B=0;ReleaseFlow();memset(&net,0,sizeof net);
    memcpy_P(net.request,setup,sizeof setup);InitUartRxBuffer();InitUartTxBuffer();
    UCSR0A=_BV(U2X0);UBRR0H=0;UBRR0L=61;UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    DDRA|=_BV(PA6);PORTA|=_BV(PA6);net.since=Now();
    if(um_session_reusable)BeginTransport();else{ResetEsp();net.state=NET_RESET;}
}
void UzeNet_Stop(void){
    if(net.state==NET_OFF){ReleaseFlow();return;}
    uint8_t clean=0;
    if(net.serial.phase==UM_READY)clean=UM_CANCEL_KERNEL(&net.serial,UART_RX_BUFFER_SIZE-1U);
    if(!clean)ResetEsp();else ReleaseFlow();
    UCSR0B=0;InitUartRxBuffer();InitUartTxBuffer();net.state=NET_OFF;net.error=0;
}
static uint8_t OneBit(uint8_t b){return b && !(b&(b-1)) && !(b&0xf0);}
static void SetLocal(uint8_t mask){net.local=0;while(!(mask&(1U<<net.local)))net.local++;}
static void Accept(uint8_t n){
    const uint8_t *v=net.serial.rx.data;
    if(v[0]!=UM_REPLY)return; /* Advisory push never grants simulation. */
    if(n<3 || (v[2]&(UM_ERROR|UM_REPAIR))){Fail(UZENET_ERROR_PROTOCOL);return;}
    if(!(v[2]&UM_OK)){
        if(n!=3){Fail(UZENET_ERROR_PROTOCOL);return;}
        if(net.op==UM_START){net.state=NET_MATCH;net.started=1;}
        /* Pending racers wait for the next intermission. Poll with a new tag;
         * retries retain the original request bytes and tag. */
        net.op=0;return;
    }
    if(net.op==UM_LOBBY){
        if(n!=9 || !v[3] || (v[3]&0xf0) || v[5]>2 || (v[6]&~v[3])){Fail(UZENET_ERROR_PROTOCOL);return;}
        if(net.request[3] && net.vote==net.request[3])net.vote=0;
        net.epoch=(uint16_t)v[7]|(uint16_t)v[8]<<8;
        net.mask=v[3];net.ready=v[6];net.phase=v[5];
    }else if(net.op==UM_START || net.op==UM_POLL){
        if(n!=10 || !OneBit(v[3]) || !v[4] || (v[4]&0xf0) || !(v[4]&v[3]) || v[5]!=1){
            Fail(UZENET_ERROR_PROTOCOL);return;
        }
        SetLocal(v[3]);net.mask=v[4];
        net.seed=(uint16_t)(v[6]^v[8])|(uint16_t)(v[7]^v[9])<<8;net.state=NET_ROOM;
    }else if(net.op==UM_SNAPSHOT){
        if((n!=7 && n!=21) || !v[3] || (v[3]&0xf0) || v[4]>2){Fail(UZENET_ERROR_PROTOCOL);return;}
        net.mask=v[3];net.phase=v[4];net.epoch=(uint16_t)v[5]|(uint16_t)v[6]<<8;
        net.held=n==21;
    }else{Fail(UZENET_ERROR_PROTOCOL);return;}
    net.op=0;
}
static uint8_t Request(uint8_t op,uint8_t n){
    net.request[2]=op;
    if(!um_request(&net.serial,net.request,n))return 0;
    net.op=op;net.requested=net.serial.since=Now();um_poll(&net.serial,Now(),32);return 1;
}
void UzeNet_Pump(void){
    if(net.state<=NET_BOOT || net.error)return;
    uint16_t now=Now();um_flow(&net.serial,FreeRx());um_poll(&net.serial,now,32);
    if(net.serial.phase==UM_FAULT){Fail(UZENET_ERROR_NO_ESP);return;}
    if(net.serial.phase>=UM_ENTRY)UCSR0B=_BV(RXEN0)|_BV(TXEN0);
    for(uint8_t budget=32;budget-- && !net.held;){
        int16_t b=UartReadChar();if(b<0)break;
        uint8_t n=um_byte(&net.serial,(uint8_t)b);
        if(net.serial.phase==UM_FAULT){Fail(UZENET_ERROR_PROTOCOL);return;}
        if(n)Accept(n);
        if(net.error)return;
    }
    um_flow(&net.serial,FreeRx());
    if(net.serial.pending){
        uint16_t age=(uint16_t)(now-net.requested);
        if(net.op!=UM_START && net.op!=UM_POLL && age>=5000U){Fail(UZENET_ERROR_CLOSED);return;}
        if((uint16_t)(now-net.serial.since)>=250 && um_retry(&net.serial))net.serial.since=now;
        return;
    }
    if(net.serial.length || net.serial.phase!=UM_READY || net.held)return;
    if(net.state==NET_CONNECT){Request(UM_START,21);net.started=1;return;}
    if(net.state==NET_PLAY && (net.vote || (uint16_t)(now-net.requested)>=100)){
        net.request[3]=net.vote;net.request[4]=net.epoch;net.request[5]=net.epoch>>8;
        Request(UM_LOBBY,3);
    }else if(net.state==NET_MATCH)Request(UM_POLL,0);
}
void UzeNet_Update(void){
    if(net.state==NET_RESET && (uint16_t)(Now()-net.since)>=34){DDRD&=(uint8_t)~_BV(PD3);net.state=NET_BOOT;net.since=Now();}
    if(net.state==NET_BOOT && (uint16_t)(Now()-net.since)>=1000)BeginTransport();
    UzeNet_Pump();
}
bool UzeNet_IsActive(void){return net.state!=NET_OFF;}
bool UzeNet_HasError(void){return net.error!=0;}
UzeNetError UzeNet_GetError(void){return (UzeNetError)net.error;}
UzeNetPhase UzeNet_GetPhase(void){
    if(net.error)return UZENET_PHASE_ERROR;
    if((net.state==NET_CONNECT || net.state==NET_MATCH) && net.started && net.serial.phase==UM_READY)return UZENET_PHASE_PLAYER;
    if(net.state<=NET_CONNECT)return UZENET_PHASE_ESP;
    return net.state==NET_LOBBY?UZENET_PHASE_PLAYER:UZENET_PHASE_STARTING;
}
bool UzeNet_LobbyAvailable(void){return !net.error && net.mask && net.state>=NET_LOBBY;}
uint8_t UzeNet_GetHumanMask(void){return net.mask;}
uint8_t UzeNet_GetReadyMask(void){return net.ready;}
void UzeNet_Ready(void){UzeNet_Action(1);}
bool UzeNet_MatchStarted(void){return !net.error && net.state==NET_ROOM;}
uint8_t UzeNet_GetLocalSlot(void){return net.local;}
uint16_t UzeNet_GetSeed(void){return net.seed;}
void UzeNet_BeginLevel(void){if(net.state==NET_ROOM && !net.error)net.state=NET_PLAY;}
uint8_t UzeNet_RoundPhase(void){return net.phase;}
uint16_t UzeNet_Epoch(void){return net.epoch;}
void UzeNet_Action(uint8_t action){if(!net.vote && action>=1 && action<=3)net.vote=action;}
bool UzeNet_TakeSnapshot(uint8_t out[14]){
    if(!net.held)return false;
    memcpy(out,net.serial.rx.data+7,14);net.held=0;return true;
}
bool UzeNet_SendSnapshot(const uint8_t *record){
    UzeNet_Pump();
    if(net.error || net.state!=NET_PLAY || !net.phase || net.held || net.vote ||
       net.serial.pending || net.serial.length || net.serial.phase!=UM_READY)return false;
    if(record)memcpy(net.request+3,record,14);
    return Request(UM_SNAPSHOT,record?14:0)!=0;
}
/* Original paired-race path is used only by the cable transport. */
bool UzeNet_ExchangeInputs(uint16_t frame,uint8_t input,int8_t turn,uint8_t *li,int8_t *lt,uint8_t *ri,int8_t *rt){
    (void)frame;(void)input;(void)turn;(void)li;(void)lt;(void)ri;(void)rt;return false;
}
#endif
