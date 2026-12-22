#include "uzenet_pipe.h"
#if WITH_UZENET
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>
#include <uzebox.h>
#include "un_minimal.h"
#include "un_cancel.h"
#include "network_compat.h"

void InitUartRxBuffer(void);
void InitUartTxBuffer(void);
uint8_t UartUnreadCount(void);
int8_t UartSendChar(uint8_t data);
int16_t UartReadChar(void);

enum {
    /* Inactive phases (pump returns immediately) */
    NET_OFF, NET_DONE, NET_FAILED,
    /* Non-RX phases (foreground-owned or waiting to send) */
    NET_ROOM, NET_RUN, NET_STEP, NET_NEXT, NET_REPAIR,
    NET_REPLAY_RUN, NET_REPLAY_STEP, NET_POLL,
    /* RX-draining lobby/status phases (no 15s gameplay timeout) */
    NET_ENTER, NET_CONNECT, NET_LOBBY_TEXT, NET_FAIL_STATUS,
    /* RX-draining timed phases (15s gameplay timeout); last 5 repoll on WAIT */
    NET_FINISH, NET_REPLAY_WAIT, NET_STATUS, NET_NAME,
    NET_BARRIER, NET_WAIT, NET_CHECK, NET_END, NET_SETTLE
};
typedef struct {
    UnMinimal serial;
    uint8_t request[12];
    uint16_t seed, since;
    uint8_t phase, slot, count, error;
    uint16_t frame;
} FrogNetwork;
static FrogNetwork net;
#define NETF_RETRY_MASK  0x07u
#define NETF_LOW_ACK     0x08u
#define NETF_BAUD_MASK   0x30u
#define NETF_BAUD_IDLE   0x00u
#define NETF_BAUD_WAIT1  0x10u
#define NETF_BAUD_WAIT2  0x20u
#define NETF_BAUD_READY  0x30u
#define NETF_FALLBACK    0x40u
#define NETF_HAS_STATUS  0x80u
#define NET_FAST_UBRR    23u
#define NET_FALL_UBRR    30u
#define NET_STATUS_COLS  17u
#define NET_STATUS_MAX   35u
static uint8_t net_flags;
static uint8_t net_saved_ubrr;
static uint8_t net_st_rev;
static uint8_t net_st_off;
static uint8_t net_req_size;
static uint8_t net_re_line;
static uint8_t net_re_tick;
static char *net_st_buf;
extern volatile uint8_t sync_pulse;
#ifdef __AVR__
typedef char network_size_check[sizeof(FrogNetwork)<=64?1:-1];
#endif
#ifndef FF_INPUT_DELAY
#define FF_INPUT_DELAY 2
#endif
#if FF_INPUT_DELAY < 1 || FF_INPUT_DELAY > 2
#error FF_INPUT_DELAY must be one or two frames
#endif
extern uint8_t frog_replaying;
extern void FrogSave(uint16_t frame);
extern void FrogRestore(uint16_t frame);
extern uint32_t FrogNetworkHash(uint16_t frame);
extern volatile uint8_t render_lines_count;
#ifndef FF_ROLLBACK_BLANK
#define FF_ROLLBACK_BLANK 0
#endif
static const uint8_t config[25] PROGMEM = {
    0,0,UM_START,'F','R','G','F','E','A','S','T',
    FF_NET_COMPAT_BYTES,0,0,0,0,1,2,0x82,FF_INPUT_DELAY,4,0
};

/* The stock 32/8-byte kernel rings are the only UART buffers. The generated
 * mixer releases PA7 on EVERY RX byte in place of a two-cycle delay. Only
 * foreground resumes it, with room for the complete ESP tail plus two bytes
 * in the AVR UART. This keeps Mode 3 + five-channel audio at 28 UART cycles. */
uint8_t um_write(uint8_t byte){return UartSendChar(byte)==0;}
static void Release(void){
#ifdef __AVR__
    __asm__ __volatile__("cbi %0,7\n\tcbi %1,7" ::
        "I" (_SFR_IO_ADDR(DDRA)), "I" (_SFR_IO_ADDR(PORTA)) : "memory");
#else
    um_drive(0);
#endif
}
/* Share the clock conversion across request/start/pump instead of inlining
 * three copies into the nearly full application ROM. */
static __attribute__((noinline)) uint16_t Now(void){return GetVsyncCounter()*17u;}
static bool Idle(void){return !(net.serial.pending | net.serial.length);}
static bool __attribute__((noinline)) ReqOp(uint8_t phase,uint8_t op,uint8_t size){
    net.request[2]=op;
    net_req_size=size;
    if(!um_request(&net.serial,net.request,size))return false;
    net.phase=phase;net.since=Now();return true;
}
static __attribute__((noinline)) void UartInit(uint8_t ubrr){
    UCSR0B=0;
    InitUartRxBuffer();InitUartTxBuffer();
    PORTD|=_BV(PD1);DDRD|=_BV(PD1);
    UCSR0A=_BV(U2X0);
    if(!ubrr){UBRR0H=1;UBRR0L=116;}
    else{UBRR0H=0;UBRR0L=ubrr;}
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    if(ubrr)UCSR0B=_BV(RXEN0)|_BV(TXEN0);
}
static void FailFinal(void){
    um_flow(&net.serial,0);
    net.phase=NET_FAILED;
    net_st_rev++;
}
void UzeNet_Init(void){UCSR0B=0;Release();}
void UzeNet_ForceError(void){
    if(net.phase==NET_FAILED || net.phase==NET_FAIL_STATUS)return;
    if(net.serial.phase==UM_READY && Idle() && net_st_buf &&
       (net_flags & NETF_BAUD_MASK)==NETF_BAUD_READY){
        net_st_off=0;
        net_flags&=(uint8_t)~NETF_HAS_STATUS;
        net.phase=NET_FAIL_STATUS;
        net.since=Now();
        net_st_rev++;
        return;
    }
    FailFinal();
}
void UzeNet_Start(uint8_t setup[25]){
    uint8_t ubrr=um_session_reusable?net_saved_ubrr:0u;
    UzeNet_Init();memset(&net,0,sizeof net);
    net_st_buf=(char *)setup;net_st_off=0;net_st_rev++;
    memcpy_P(setup,config,sizeof config);
    UartInit(ubrr);
    if(!ubrr)um_session_reusable=0;
    net_flags=ubrr?(uint8_t)(NETF_BAUD_READY|(ubrr==NET_FALL_UBRR?NETF_FALLBACK:0u)):0u;
    um_reconnect(&net.serial,Now(),13,2);
    net.phase=NET_ENTER;
}
void UzeNet_Stop(void){
    uint8_t cancelled=0;
    if((net_flags & NETF_BAUD_MASK)==NETF_BAUD_READY)
        cancelled=UM_CANCEL_WAIT(&net.serial,(uint8_t)(31u-UartUnreadCount()),UartReadChar(),Now(),WaitVsync(1));
    UCSR0B=0;
    frog_replaying=0;
    net.phase=NET_OFF;
    net_saved_ubrr=cancelled?((net_flags & NETF_FALLBACK)?NET_FALL_UBRR:NET_FAST_UBRR):0u;
    net_flags&=(uint8_t)~NETF_HAS_STATUS;
    if(!cancelled){
        um_abort(&net.serial); /* Release GPIO0 before resetting the ESP. */
        PORTD&=(uint8_t)~_BV(PD3);DDRD|=_BV(PD3);
        WaitVsync(2);DDRD&=(uint8_t)~_BV(PD3);
    }
    InitUartRxBuffer();InitUartTxBuffer();
}
bool UzeNet_HasError(void){return net.phase==NET_FAILED || net.phase==NET_FAIL_STATUS;}
bool UzeNet_HasRepair(void){return net.phase==NET_REPAIR || frog_replaying;}
bool __attribute__((noinline)) UzeNet_MatchStarted(void){return net.phase==NET_ROOM && Idle();}
uint8_t UzeNet_GetLocalSlot(void){return net.slot;}
uint16_t UzeNet_GetSeed(void){return net.seed;}
uint8_t UzeNet_GetError(void){return net.error;}
const char *UzeNet_StatusText(void){return (net_flags & NETF_HAS_STATUS)?net_st_buf:(const char *)0;}
uint8_t UzeNet_StatusRev(void){return net_st_rev;}
UzeNetPhase UzeNet_GetPhase(void){
    if(net.phase<=NET_DONE)return UZENET_PHASE_OFF;
    if(UzeNet_HasError())return UZENET_PHASE_ERROR;
    if(net.phase==NET_ENTER)return UZENET_PHASE_CONNECTING;
    if(net.phase==NET_CONNECT || net.phase==NET_POLL || net.phase==NET_LOBBY_TEXT)
        return UZENET_PHASE_WAITING_PLAYER;
    return UZENET_PHASE_MATCH;
}

static uint8_t __attribute__((noinline)) StartBaud(uint8_t fb){
    if(!um_set_baud_cap(&net.serial,net.request,fb?115200UL:149148UL,fb?0u:12u))return 0;
    net_flags=(uint8_t)((net_flags&(uint8_t)~NETF_BAUD_MASK)|(fb?NETF_BAUD_WAIT2:NETF_BAUD_WAIT1));
    net.since=Now();
    return 1;
}
static uint8_t IsBaudWait(void){
    uint8_t bs=net_flags & NETF_BAUD_MASK;
    return net.phase==NET_ENTER && (bs==NETF_BAUD_WAIT1 || bs==NETF_BAUD_WAIT2);
}

static void __attribute__((noinline)) HandleStatusText(uint8_t st,uint8_t n,uint8_t *v){
    uint8_t off=net_st_off;
    if(st==UM_OK && n>=7 && v[6]==off){
        uint8_t total=v[5]>NET_STATUS_MAX?NET_STATUS_MAX:v[5];
        uint8_t chunk=n-7u;
        for(uint8_t i=0;i<chunk && off<total;i++){
            uint8_t c=v[7+i];
            if(c>='a' && c<='z')c-=(uint8_t)('a'-'A');
            net_st_buf[off++]=(char)c;
        }
        net_st_buf[off]=0;
        if(chunk && off<total){net_st_off=off;return;}
        if(net_st_buf[0]){
            uint8_t h=1;
            for(uint8_t i=0;i<off;i++)h=(uint8_t)((h<<1)^(uint8_t)net_st_buf[i]);
            net_flags|=NETF_HAS_STATUS;
            net_st_rev=h;
        }
    }
    net_st_off=0;
    if(net.phase==NET_FAIL_STATUS){FailFinal();return;}
    net.phase=NET_POLL;net.since=Now();
}

void UzeNet_Pump(void){
    if(net.phase<=NET_FAILED)return;
    uint16_t now=Now();um_poll(&net.serial,now,7);
    uint8_t sp=net.serial.phase;
    uint8_t cold=(net.phase==NET_ENTER && (net_flags & NETF_BAUD_MASK)==NETF_BAUD_IDLE);
    if(sp==UM_FAULT){
        if(cold && (net_flags & NETF_LOW_ACK) && (net_flags & NETF_RETRY_MASK)<5u){
            net_flags=(uint8_t)((net_flags & NETF_RETRY_MASK)+1u);
            UartInit(0);
            um_start(&net.serial,now,13,2);
            return;
        }
        FailFinal();return;
    }
    if(cold){
        if(sp==UM_LOW_ACK)net_flags|=NETF_LOW_ACK;
        else net_flags&=(uint8_t)~NETF_LOW_ACK;
    }
    if(sp>=UM_ENTRY && sp<=UM_READY)UCSR0B=_BV(RXEN0)|_BV(TXEN0);
    if(sp==UM_READY){
        if(Idle()){
            uint8_t ph=net.phase;
            if(ph==NET_ENTER){
                if(cold)StartBaud(0);
                else if((net_flags & NETF_BAUD_MASK)==NETF_BAUD_READY &&
                        um_request(&net.serial,(uint8_t *)net_st_buf,21)){
                    net.phase=NET_CONNECT;net.since=now;
                }
            }else if(ph==NET_POLL && (uint16_t)(now-net.since)>=100u){
                ReqOp(NET_CONNECT,UM_POLL,0);
            }else if(ph==NET_LOBBY_TEXT || ph==NET_FAIL_STATUS){
                net.request[2]=UM_STATUS_TEXT;
                net.request[3]=NET_STATUS_COLS;
                net.request[4]=2u;
                net.request[5]=net_st_off;
                net.request[6]=(uint8_t)(UM_TXT_WAIT_OPPONENT|UM_TXT_PREFER_NAME);
                um_request(&net.serial,net.request,4);
            }else if(ph>=NET_BARRIER &&
                     ((uint8_t)(net_re_line-sync_pulse)>=48u ||
                      (uint8_t)GetVsyncCounter()!=net_re_tick)){
                um_request(&net.serial,net.request,net_req_size);
            }
        }
        if(!net.serial.pending)net.serial.since=now;
        else if((uint16_t)(now-net.serial.since)>=250 && um_retry(&net.serial))
            net.serial.since=now;
    }
    uint8_t budget=32;
    /* Retain the validated ROOM/RUN record until the game has consumed it. */
    while(net.phase>=NET_ENTER && budget--){
        int16_t byte=UartReadChar();if(byte<0)break;
        uint8_t n=um_byte(&net.serial,(uint8_t)byte);if(!n)continue;
        uint8_t *v=net.serial.rx.data;
        if(IsBaudWait()){
            uint8_t bs=net_flags & NETF_BAUD_MASK;
            if(v[0]==UN_SET_BAUD_REPLY && n==6){
                uint8_t fb=(bs==NETF_BAUD_WAIT2);
                um_flow(&net.serial,0);
                WaitVsync(2);
                net_flags=(uint8_t)(NETF_BAUD_READY|(fb?NETF_FALLBACK:0u));
                UartInit(fb?NET_FALL_UBRR:NET_FAST_UBRR);
                net.since=Now();
                continue;
            }
            if(v[0]==UN_ERROR && v[1]==UN_SET_BAUD && bs==NETF_BAUD_WAIT1 && StartBaud(1))
                continue;
            FailFinal();break;
        }
        if(v[0]!=UM_REPLY)continue;
        uint8_t st=v[2]&(uint8_t)~UM_OOB;
        uint8_t ph=net.phase;
        if(ph==NET_LOBBY_TEXT || ph==NET_FAIL_STATUS){
            HandleStatusText(st,n,v);
            if(net.phase==NET_FAILED)break;
            continue;
        }
        if((ph==NET_WAIT || ph==NET_SETTLE) && st==UM_REPAIR && n==5){
            uint8_t distance=(uint8_t)(net.frame-v[3]);
            if(!distance || distance>4 || distance!=v[4]){UzeNet_ForceError();break;}
            net.count=distance;net.phase=NET_REPAIR;continue;
        }
        if(st!=UM_OK){
            if(!st && n==3){
                if(ph==NET_CONNECT){net_st_off=0;net.phase=NET_LOBBY_TEXT;continue;}
                if(ph==NET_NAME){net.count=0;net.phase=NET_ROOM;continue;}
                if(ph>=NET_BARRIER){
                    net_re_line=sync_pulse;
                    net_re_tick=(uint8_t)GetVsyncCounter();
                    continue;
                }
            }
            /* The other console can finish END before our END reply. */
            if((ph==NET_END || ph==NET_STATUS) && n==4 &&
               st==UM_ERROR && (v[3]==9 || v[3]==3)){
                net.phase=NET_DONE;continue;
            }
            net.error=n==4?v[3]:1;UzeNet_ForceError();break;
        }
        if(ph==NET_CONNECT && n==10 && (v[3]==1 || v[3]==2) &&
           v[4]==3 && v[5]==2){
            net.slot=v[3]-1;
            net.seed=((uint16_t)v[6]|((uint16_t)v[7]<<8)) ^
                     ((uint16_t)v[8]|((uint16_t)v[9]<<8));
            if(!net.seed)net.seed=0xace1;
            net_flags&=(uint8_t)~NETF_HAS_STATUS;
            net.phase=NET_ROOM;
        }else if(ph==NET_NAME && n>=5 && v[3]==net.request[3] && v[4]<=16 && n==5+v[4]){
            net.count=v[4];net.phase=NET_ROOM;
        }else if(ph==NET_SETTLE && n==3)net.phase=NET_ROOM;
        else if(ph==NET_WAIT && n==7)net.phase=NET_RUN;
        else if(ph==NET_REPLAY_WAIT && net.count && n==5+4*net.count &&
                v[3]==(uint8_t)(net.frame-net.count) && v[4]==net.count)net.phase=NET_REPLAY_RUN;
        else if(ph==NET_REPLAY_WAIT && n==3 && !net.count){
#ifdef __AVR__
            __asm__ __volatile__(".global frog_replay_done\nfrog_replay_done:" ::: "memory");
#endif
            frog_replaying=0;net.phase=NET_NEXT;
        }else if(ph==NET_STATUS && n==14){
            if(v[3]&2){net.error=6;UzeNet_ForceError();}
            else if((v[3]&1) && v[12]==3 && !v[13] &&
                    v[4]==(uint8_t)(net.frame-6) && v[5]==(uint8_t)((net.frame-6)>>8) && !v[6] && !v[7])net.phase=NET_NEXT;
            else net.phase=NET_FINISH;
        }
        else if((ph==NET_BARRIER || ph==NET_CHECK || ph==NET_FINISH) && n==3)
            net.phase=NET_NEXT;
        else if(ph==NET_END && n==3)net.phase=NET_DONE;
        else{net.error=1;UzeNet_ForceError();}
    }
    if(net.phase<=NET_FAILED){if(net.phase==NET_DONE)Release();return;}
    if(net.serial.phase==UM_FAULT){FailFinal();return;}
    net.serial.ready=0;
    um_flow(&net.serial,UartUnreadCount()?0:31);
    now=Now();
    if((IsBaudWait() && (uint16_t)(now-net.since)>=2000u) ||
       (net.phase==NET_FAIL_STATUS && (uint16_t)(now-net.since)>=400u)){FailFinal();return;}
    /* Matchmaking may wait indefinitely; a stalled live game may not. */
    if(net.phase>=NET_FINISH && (uint16_t)(now-net.since)>=15000u)UzeNet_ForceError();
}
void UzeNet_Update(void){UzeNet_Pump();}
uint8_t UzeNet_ReadName(uint8_t seat,char *name){
    net.count=0;
    for(uint8_t tries=0;tries<60 && !UzeNet_HasError();tries++){
        if(!UzeNet_MatchStarted())break;
        net.request[3]=seat;net.request[4]=16;
        ReqOp(NET_NAME,UM_DISPLAY_NAME,2);
        while((net.phase==NET_NAME || !Idle()) && !UzeNet_HasError())UzeNet_Pump();
        if(net.count)break;
        Release();WaitVsync(1);
    }
    uint8_t n=net.count;
    for(uint8_t i=0;i<n;i++){
        uint8_t c=net.serial.rx.data[5+i];
        if(c>='a' && c<='z')c-='a'-'A';
        name[i]=c;
    }
    name[n]=0;return n;
}
void UzeNet_BeginRound(void){
    if(!UzeNet_MatchStarted()){UzeNet_ForceError();return;}
    net.frame=0;frog_replaying=0;FrogSave(0);
    net.request[3]=1;ReqOp(NET_BARRIER,UM_BARRIER,1);
}
/* Drain predictions before borrowing game storage for local score/name entry.
 * A SETTLE repair follows the ordinary replay path, then retries this gate.
 * NET_ROOM parks QueueInput while presentation runs independently on each AVR. */
bool UzeNet_ScoreReady(void){
    if(net.phase==NET_NEXT && Idle())ReqOp(NET_SETTLE,UM_SETTLE,0);
    return UzeNet_MatchStarted();
}
void UzeNet_ResumeRound(void){
    net.request[3]=2;ReqOp(NET_BARRIER,UM_BARRIER,1);
    while((net.phase!=NET_NEXT || !Idle()) && !UzeNet_HasError()){
        /* Name entry has no time limit; keep the ready peer waiting too. */
        net.since=Now();UzeNet_Pump();
    }
}
void UzeNet_QueueInput(uint16_t input){
    if(net.phase==NET_NEXT && Idle()){
        /* X/B and R/L have identical effects in every network game/menu
         * state. Select alone does nothing; preserve the complete quit chord.
         * Canonicalize before prediction, not against delayed local state. */
        if(input&BTN_X)input=(input&~BTN_X)|BTN_B;
        if(input&BTN_SR)input=(input&~BTN_SR)|BTN_SL;
        if(!(input&BTN_START))input&=~BTN_SELECT;
        net.request[3]=(uint8_t)input;net.request[4]=input>>8;
        ReqOp(NET_WAIT,UM_EXCHANGE,2);UzeNet_Pump();
    }
}
bool UzeNet_ExchangeInputs(uint16_t input,uint16_t *p0,uint16_t *p1){
    UzeNet_Pump();
    if(net.phase==NET_REPAIR && Idle()){
        frog_replaying=1;
        /* Skip sprite compositing during repair, retaining background video.
         * Full scanline blanking remains an explicit profiling option only. */
        SetSpriteVisibility(false);
        if(FF_ROLLBACK_BLANK)render_lines_count=0;
        FrogRestore(net.frame-net.count);
        net.request[3]=UM_BURST_REPLAY;
        net.request[4]=net.count;net.request[5]=16;ReqOp(NET_REPLAY_WAIT,UM_BURST,3);
    }
    if(!frog_replaying)UzeNet_QueueInput(input);
    if((net.phase!=NET_RUN && net.phase!=NET_REPLAY_RUN) || !Idle())return false;
    uint8_t *v=net.serial.rx.data+3;
    if(frog_replaying)v+=2+4*(net.serial.rx.data[4]-net.count);
    *p0=(uint16_t)v[0]|((uint16_t)v[1]<<8);
    *p1=(uint16_t)v[2]|((uint16_t)v[3]<<8);
    net.phase=frog_replaying?NET_REPLAY_STEP:NET_STEP;return true;
}
static void Check(uint16_t frame){
    uint32_t index=frame;
    uint32_t hash=FrogNetworkHash(frame+1);
    memcpy(net.request+3,&index,4);memcpy(net.request+7,&hash,4);
    ReqOp(NET_CHECK,UM_CHECK,8);
}
static __attribute__((noinline)) void WaitIdle(void){
    while((!Idle() || net.phase==NET_CHECK) && !UzeNet_HasError())UzeNet_Pump();
}
void UzeNet_CompleteFrame(void){
    if(net.phase==NET_REPLAY_STEP){
        FrogSave(net.frame- --net.count);
        if(net.count)net.phase=NET_REPLAY_RUN;
        else{net.request[3]=(uint8_t)net.frame;ReqOp(NET_REPLAY_WAIT,UM_BURST_ACK,1);}
    }else if(net.phase==NET_STEP){
        FrogSave(++net.frame);
        /* At RUN f, window=4 guarantees f-4 is already released. Hash the
         * saved state AFTER f-5, never speculative current state. */
        if(net.frame>=6 && (net.frame&63)==6)Check(net.frame-6);
        else net.phase=NET_NEXT;
    }
}
void UzeNet_EndRound(void){
    uint16_t start=Now();
    WaitIdle();
    if(UzeNet_HasError())return;
    /* Game logic freezes on the terminal frame, then simulates five more
     * grants to move it outside the prediction window. Both peers submit
     * that same confirmed checkpoint and wait for both hashes before END.
     * A barrier cannot be used here: newer frozen grants may be predicted. */
    Check(net.frame-6);
    WaitIdle();
    if(UzeNet_HasError())return;
    net.phase=NET_FINISH;
    /* Retain STATUS through an in-flight retry even if its reply arrived. */
    while((net.phase!=NET_NEXT || !Idle()) && net.phase!=NET_DONE && !UzeNet_HasError()){
        if(net.phase==NET_FINISH && Idle())ReqOp(NET_STATUS,UM_CHECK_STATUS,0);
        UzeNet_Pump();
        if((uint16_t)(Now()-start)>=15000u)UzeNet_ForceError();
    }
    if(net.phase==NET_DONE || UzeNet_HasError())return;
    ReqOp(NET_END,UM_END,0);
    while(net.phase!=NET_DONE && !UzeNet_HasError())UzeNet_Pump();
}
#endif
