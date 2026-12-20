#include "UzeNet.h"
#include "un_cancel.h"
#if WITH_UZENET
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include <string.h>
#include "NetworkWorkspace.h"
#include "WolfAudio.h"
#include "Player.h"
#include "Platform.h"
#include "../../../custom-firmware/client/un_minimal.h"
#include "../../../uzenet-uzebox-client/uzenet_rom_identity.h"
void InitUartRxBuffer(void);
void InitUartTxBuffer(void);
u8 UartUnreadCount(void);
bool IsUartTxBufferFull(void);
s8 UartSendChar(u8 data);
s16 UartReadChar(void);
enum { NET_OFF, NET_BOOT, NET_ESCAPE, NET_PROBE, NET_CHECK, NET_SPEED, NET_SETTLE, NET_RESUME, NET_DRAIN, NET_ENTER, NET_CONNECT, NET_ROOM, NET_WAIT, NET_RUN, NET_BARRIER, NET_FAILED };
typedef struct {
    UnMinimal serial;
    uint8_t request[25];
    uint16_t seed;
    uint8_t phase, slot, error, barrier, label, fastBaud, replyMatch, speedSet, connectTries;
    uint16_t inputs[UZENET_INPUT_DELAY_FRAMES+1];
    uint8_t inputCount;
} WolfPeer;
typedef char peer_workspace_fits[sizeof(WolfPeer)<=NETWORK_WORKSPACE_SIZE?1:-1];
#define peer (*(WolfPeer *)Network_workspace.bytes)
UZENET_ROM_IDENTITY_DEFINE(identity,"WOLF3DFX",WOLF_RELEASE_BUILD);
/* Two-byte inputs, redundant UDP, deferred replies, two-frame delay, no prediction. */
static const uint8_t setup[25] PROGMEM={0,0,UM_START,
    'W','O','L','F','3','D','F','X',WOLF_RELEASE_BUILD,0,0,0,
    0,0,0,0,1,2,0xc2,UZENET_INPUT_DELAY_FRAMES,0,0};
static uint16_t now(void){return GetVsyncCounter()*17u;}
static void retireInput(void){
    if(peer.inputCount){
        --peer.inputCount;
        memmove(peer.inputs,peer.inputs+1,peer.inputCount*sizeof(peer.inputs[0]));
    }
}
static const char speed[] PROGMEM="\r\nAT+UART_CUR=115200,8,1,0,0\r\n";
static const char resume[] PROGMEM="AT+CIPSEND\r\n";
static const char probe[] PROGMEM="\r\nAT\r\n";
static void fail(uint8_t error){peer.error=error;peer.phase=NET_FAILED;um_flow(&peer.serial,0);}
static void resetModule(void){
    um_abort(&peer.serial);
    PORTD&=(uint8_t)~_BV(PD3);DDRD|=_BV(PD3);
    uint16_t started=GetVsyncCounter();
    while((uint16_t)(GetVsyncCounter()-started)<2)WolfAudio_service();
    PORTD|=_BV(PD3);
}
uint8_t um_write(uint8_t byte){
    if(IsUartTxBufferFull())return 0;
    UartSendChar(byte);return 1;
}
static uint8_t request(uint8_t opcode,uint8_t count,uint8_t phase){
    if(peer.serial.pending || peer.serial.length)return 0;
    peer.request[2]=opcode;
    if(!um_request(&peer.serial,peer.request,count))return 0;
    peer.phase=phase;return 1;
}
void UzeNet_Start(void){
    UCSR0B=0;memset(&peer,0,sizeof peer);
    if(!um_session_reusable)resetModule(); /* Cold entry restores the saved tunnel. */
    UZENET_ROM_IDENTITY_KEEP(identity);
    /* Provisioning owns the saved authenticated Room connection. */
    DDRA|=_BV(PA6);PORTA|=_BV(PA6);
    PORTD|=_BV(PD3);DDRD|=_BV(PD3);
    UCSR0A=_BV(U2X0);UBRR0H=1;UBRR0L=0x74;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    InitUartRxBuffer();InitUartTxBuffer();
    memcpy_P(peer.request,setup,sizeof setup);
    peer.inputCount=UZENET_INPUT_DELAY_FRAMES;
    peer.slot=255;peer.phase=NET_BOOT;peer.serial.since=now();
    if(um_session_reusable){UBRR0H=0;UBRR0L=30;um_reconnect(&peer.serial,now(),13,2);peer.serial.tx=peer.request;peer.phase=NET_ENTER;}
    UCSR0B=_BV(RXEN0)|_BV(TXEN0);
}
void UzeNet_Stop(void){
    if(peer.phase && UM_CANCEL_KERNEL(&peer.serial,63u)){UCSR0B=0;peer.phase=NET_OFF;return;}
    if(!peer.phase)return;
    UCSR0B=0;
    /* Release GPIO0 before reset to avoid entering the ESP bootloader. */
    resetModule();peer.phase=NET_OFF;
}
void UzeNet_Pump(void){
    if(peer.phase==NET_OFF || peer.phase==NET_FAILED)return;
    uint16_t time=now();
    if(peer.phase<NET_ENTER){
        /* Escape the saved tunnel, verify the baud, then switch temporarily. */
        while(UartUnreadCount()){
            uint8_t b=(uint8_t)UartReadChar();
            if(peer.phase==NET_PROBE || peer.phase==NET_CHECK){
                if(b=='O')peer.replyMatch=1;
                else if(b=='K' && peer.replyMatch==1)peer.replyMatch=2;
                else if(peer.replyMatch!=2)peer.replyMatch=0;
            }
            if((peer.phase==NET_RESUME || peer.phase==NET_DRAIN) && b=='>')peer.replyMatch=1;
        }
        uint16_t elapsed=time-peer.serial.since;
        if(peer.phase==NET_BOOT && elapsed>=1100){
            um_write('+');um_write('+');um_write('+');
            peer.phase=NET_ESCAPE;peer.serial.since=time;
        }else if(peer.phase==NET_ESCAPE && elapsed>=1100){
            peer.phase=NET_PROBE;peer.serial.pos=0;peer.replyMatch=0;
        }else if(peer.phase==NET_PROBE){
            uint8_t b=pgm_read_byte(probe+peer.serial.pos);
            if(b){if(um_write(b))peer.serial.pos++;}
            else{peer.phase=NET_CHECK;peer.serial.since=time;}
        }else if(peer.phase==NET_CHECK && peer.replyMatch==2){
            peer.phase=peer.speedSet?NET_RESUME:NET_SPEED;peer.serial.pos=0;
            peer.replyMatch=0;
        }else if(peer.phase==NET_SPEED){
            uint8_t b=pgm_read_byte(speed+peer.serial.pos);
            if(b){if(um_write(b))peer.serial.pos++;}
            else{peer.phase=NET_SETTLE;peer.serial.since=time;}
        }else if(peer.phase==NET_SETTLE && elapsed>=200){
            UCSR0B=0;UBRR0H=0;UBRR0L=30;
            InitUartRxBuffer();InitUartTxBuffer();
            UCSR0B=_BV(RXEN0)|_BV(TXEN0);
            peer.speedSet=1;peer.replyMatch=0;
            peer.phase=NET_PROBE;peer.serial.pos=0;
        }else if(peer.phase==NET_CHECK && elapsed>=1500){
            /* A module may be provisioned at either supported boot rate. */
            if(peer.fastBaud || peer.speedSet){fail(UZENET_ERROR_NO_ESP);return;}
            peer.fastBaud=1;UCSR0B=0;UBRR0H=0;UBRR0L=30;
            resetModule();
            InitUartRxBuffer();InitUartTxBuffer();
            UCSR0B=_BV(RXEN0)|_BV(TXEN0);
            peer.phase=NET_BOOT;peer.serial.since=time;
        }else if(peer.phase==NET_RESUME){
            uint8_t b=pgm_read_byte(resume+peer.serial.pos);
            if(b){if(um_write(b))peer.serial.pos++;}
            else{peer.phase=NET_DRAIN;peer.serial.since=time;}
        }else if(peer.phase==NET_DRAIN && elapsed>=200 && peer.replyMatch){
            UCSR0B=0;InitUartRxBuffer();InitUartTxBuffer();
            um_start(&peer.serial,time,13,2);peer.serial.tx=peer.request;
            peer.phase=NET_ENTER;
        }else if(peer.phase==NET_DRAIN && elapsed>=1000){
            if(++peer.connectTries>=10){fail(UZENET_ERROR_SERVER);return;}
            peer.phase=NET_RESUME;peer.serial.pos=0;
        }
        return;
    }
    um_flow(&peer.serial,peer.phase==NET_RUN?0:63-UartUnreadCount());
    um_poll(&peer.serial,time,15);
    if(peer.serial.phase==UM_FAULT){fail(UZENET_ERROR_PROTOCOL);return;}
    if(peer.serial.phase>=UM_ENTRY && peer.serial.phase<=UM_READY)
        UCSR0B=_BV(RXEN0)|_BV(TXEN0);
    if(peer.serial.phase==UM_READY){
        if(peer.phase==NET_ENTER){
            if(um_request(&peer.serial,peer.request,21))peer.phase=NET_CONNECT;
        }else if(peer.phase==NET_ROOM && peer.barrier && !peer.serial.pending && !peer.serial.length){
            peer.request[3]=peer.label;request(UM_BARRIER,1,NET_BARRIER);
        }
        if(!peer.serial.pending)peer.serial.since=time;
        else if((uint16_t)(time-peer.serial.since)>=250 && um_retry(&peer.serial))peer.serial.since=time;
    }
    uint8_t budget=32;
    while(peer.phase!=NET_RUN && budget-- && UartUnreadCount()){
        uint8_t n=um_byte(&peer.serial,(uint8_t)UartReadChar());if(!n)continue;
        uint8_t *v=peer.serial.rx.data;if(v[0]!=UM_REPLY)continue;
        if((v[2]&(UM_OK|UM_ERROR|UM_REPAIR))!=UM_OK){fail(UZENET_ERROR_PROTOCOL);break;}
        if(peer.phase==NET_CONNECT && n==10 && (v[3]==1 || v[3]==2) && v[4]==3 && v[5]==2){
            peer.slot=v[3]-1;peer.seed=(uint16_t)v[6]|((uint16_t)v[7]<<8);peer.phase=NET_ROOM;
        }else if(peer.phase==NET_WAIT && n==7)peer.phase=NET_RUN;
        else if(peer.phase==NET_BARRIER && n==3){peer.barrier=0;peer.phase=NET_ROOM;}
        else{fail(UZENET_ERROR_PROTOCOL);break;}
    }
    /* A reply already in flight at the level boundary must be retired before
     * queuing the barrier. Both peers fence the same granted firmware frame. */
    if(peer.barrier && peer.phase==NET_RUN && !peer.serial.length){retireInput();peer.phase=NET_ROOM;}
    /* Max escaped reply fits the existing 63-byte usable ring. No push credit;
     * one outstanding request. Hold the decoded reply until simulation consumes it. */
    um_flow(&peer.serial,peer.phase==NET_RUN?0:63-UartUnreadCount());
}
void UzeNet_Update(void){UzeNet_Pump();}
bool UzeNet_IsActive(void){return peer.phase!=NET_OFF;}
bool UzeNet_HasError(void){return peer.phase==NET_FAILED;}
UzeNetError UzeNet_GetError(void){return peer.error;}
UzeNetPhase UzeNet_GetPhase(void){
    if(peer.phase==NET_FAILED)return UZENET_PHASE_ERROR;
    if(peer.phase<NET_ENTER)return UZENET_PHASE_ESP;
    if(peer.phase==NET_ENTER)return UZENET_PHASE_SERVER;
    return peer.slot<2?UZENET_PHASE_STARTING:UZENET_PHASE_PLAYER;
}
bool UzeNet_MatchStarted(void){return peer.slot<2 && peer.phase!=NET_FAILED;}
uint8_t UzeNet_GetLocalSlot(void){return peer.slot;}
uint16_t UzeNet_GetSeed(void){return peer.seed;}
void UzeNet_BeginLevel(uint8_t label){peer.label=label;peer.barrier=1;}
bool UzeNet_WaitingForLevel(void){return peer.barrier!=0;}
bool UzeNet_InputReady(void){return (peer.phase==NET_RUN && !peer.serial.length) || peer.phase==NET_FAILED;}
void UzeNet_PredictView(Player *view){
    if(peer.barrier || peer.phase<NET_ROOM || peer.phase>NET_RUN)return;
    /* Replay only unconfirmed local motion on a copy. Never fire, collect,
     * open doors, update RNG or write the predicted pose into the world. */
    for(uint8_t i=0;i<peer.inputCount;i++)Player_predictMotion(view,peer.inputs[i]);
    Player_predictMotion(view,Platform_readInput());
}
void UzeNet_QueueInputs(uint8_t input,int8_t turn){
    if(!peer.barrier && peer.phase==NET_ROOM && !peer.serial.pending && !peer.serial.length){
        peer.request[3]=input;peer.request[4]=(uint8_t)turn;
        if(request(UM_EXCHANGE,2,NET_WAIT)){
            if(peer.inputCount<UZENET_INPUT_DELAY_FRAMES+1)
                peer.inputs[peer.inputCount++]=(uint16_t)input|((uint16_t)(uint8_t)turn<<8);
        }
        UzeNet_Pump();
    }
}
bool UzeNet_ExchangeInputs(uint16_t frame,uint8_t input,int8_t turn,
    uint8_t *local,int8_t *localTurn,uint8_t *remote,int8_t *remoteTurn){
    (void)frame;UzeNet_Pump();if(peer.barrier)return false;
    if(peer.phase==NET_RUN){
        if(peer.serial.length)return false;
        const uint8_t *v=peer.serial.rx.data+3;uint8_t offset=peer.slot*2;
        *local=v[offset];*localTurn=(int8_t)v[offset+1];
        *remote=v[offset^2];*remoteTurn=(int8_t)v[(offset^2)+1];
        retireInput();peer.phase=NET_ROOM;return true;
    }
    UzeNet_QueueInputs(input,turn);
    return false;
}
#endif
