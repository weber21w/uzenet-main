/* Modern Uzenet v4: symmetric confirmed inputs, automatic two-seat drop-in.
 * The ESP owns matchmaking/retries; the game owns frozen world transfer. */
#include "link.h"
#include "saves.h"
#include "monsters.h"
#include "network/uart.h"
#include "network/snapshot.h"
#include "spi-small.h"
#include "audio/2a03.h"
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "network/compat.h"
#include "un_flow.h"
_Static_assert(UN_PA7_RX_TAIL_RESERVE(115200UL)==13,"Update bootstrap's UART tail reserve");
extern volatile u8 s240_enabled,s240_busy;
extern GAME_STATE u8 gauntlet_level;
extern volatile u8 gauntlet_ready;
extern u8 gauntlet_demo;
extern u8 gauntlet_online;
extern GAME_STATE u16 gauntlet_asset_crc;
extern volatile u8 SpeechEnabled;
extern void GameError(u8 code);
extern void GameAudioStart(void);
extern void RestorePairLut(void);
/* Header + the exact legacy mutable regions, including serialized SRAM. */
#define NET_STATE_MAX 32528U
#define NET_BASE 16384U
#define NET_STREAM 46976UL
#define gn_size local_input[2]
#define gn_crc local_input[1]
extern u8 LinkBaseline(void);
extern void LinkJoinScreen(void);
#define NET_DELAY 2
static const char state_magic[] PROGMEM="GND3";
static UnMinimal serial __attribute__((used));
asm(".global serial");
/* TX and RX never run concurrently in the foreground. Reconstruct retries
 * from the frozen gn_operation instead of retaining a second 25-byte buffer. */
#define net_body serial.rx.data
#define net_boot serial.tag
#define net_position serial.pos
#define net_matched serial.rx.count
#define net_ready serial.ready
#define net_since serial.since
#ifdef __AVR__
/* The same upper-row gaps used by the legacy transport. SD scratch ends
 * below row four; descriptors stop at 92, pixel cache starts at 95. */
extern u8 s240_workspace[];
#define gn_phase s240_workspace[4*256+93]
#define gn_reply s240_workspace[4*256+94]
#define gn_prefix s240_workspace[4*256+255]
#define gn_hero s240_workspace[5*256+93]
#define gn_control s240_workspace[5*256+94]
#define gn_operation s240_workspace[5*256+255]
#define gn_offset (*(u16 *)(void *)(s240_workspace+6*256+93))
#define gn_last_reply (*(u16 *)(void *)(s240_workspace+7*256+93))
#else
static u8 gn_phase,gn_reply,gn_prefix,gn_hero,gn_control,gn_operation;
static u16 gn_last_reply,gn_offset;
#endif
volatile u8 link_state,link_error;
volatile u16 link_frame,link_retries;
/* Three samples cover fixed two-frame delay plus the current transaction.
 * The bounded display preview consumes the oldest sample and live pad only. */
u16 local_input[3];
u8 input_latched;
enum {N_OFF,N_BOOT,N_ENTRY,N_FORMAT,N_CAPS,N_START,N_MATCH,N_READY,N_INPUT,
      N_JOIN_BEGIN,N_JOIN_DATA,N_JOIN_FINISH,N_NAME,N_BARRIER,N_FAILED,
      N_LOAD,N_REBUILD,N_RESTORE,N_PREPARE};
static u16 Now(void){return GetVsyncCounter()*17U;}
static u8 Idle(void){return !(serial.pending|serial.length);}
static void Fail(u8 code){
    link_error=code;um_abort(&serial);GnUartStop();gn_phase=N_FAILED;
    link_state=4;GameError(10);
}
#if !defined(__AVR__) || GAUNTLET_C_REFERENCE
static u8 Request(u8 op,u8 n){
    if(!Idle())return 0;
    net_body[2]=op;
    if(!um_request(&serial,net_body,n))return 0;
    gn_operation=op;net_since=Now();return 1;
}
static void SendOperation(u8 op);
#else
extern void SendOperation(u8 op);
#endif
static void Baud(u16 rate){GnUartInit(rate);}
#if !defined(__AVR__) || GAUNTLET_C_REFERENCE
static void Bootstrap(void){
    u16 now=Now();
    if((u16)(now-gn_last_reply)>=14336U){Fail(1);return;}
    if(!net_boot){
        if((u16)(now-net_since)<1024U)return;
        um_start(&serial,now,13,2);
        net_boot=1;
        return;
    }
    if(net_boot==3 || net_boot==5){
        um_flow(&serial,0);
        if((u16)(now-net_since)<34U)return;
        Baud(net_boot==3?23:30);serial.tag=0;gn_phase=N_ENTRY;gn_last_reply=now;return;
    }
    for(u8 count=0;count<32;++count){
        GnUartFlow(&serial);um_poll(&serial,now,8);
        if(serial.phase==UM_FAULT){
            if((net_boot&7)==1 && net_boot<0x50){
                u8 next=net_boot+0x10;
                Baud(372);
                um_start(&serial,now,13,2);
                net_boot=next;
                return;
            }
            Fail(1);return;
        }
        s16 b=GnUartRead();
        if(b>=0){
            u8 n=um_byte(&serial,(u8)b);
            if(n && (net_boot==2 || net_boot==4)){
                if(n==6 && serial.rx.data[0]==UN_SET_BAUD_REPLY){
                    um_flow(&serial,0);net_boot++;net_since=now;return;
                }
                if(net_boot==2 && n==3 && serial.rx.data[0]==UN_ERROR && serial.rx.data[1]==UN_SET_BAUD){
                    net_boot=4;
                    if(um_set_baud_cap(&serial,net_body,115200UL,0))net_since=now;
                    return;
                }
                Fail(1);return;
            }
        }
    }
    if(serial.length)return;
    if(serial.pending){
        if((u16)(now-net_since)<256U)return;
        serial.pending=0;
    }else if(serial.phase!=UM_READY)return;
    if(net_boot==4){
        if(um_set_baud_cap(&serial,net_body,115200UL,0)){net_boot=4;net_since=now;}
    }else if(um_set_baud_cap(&serial,net_body,149148UL,12)){net_boot=2;net_since=now;}
}
#else
extern void Bootstrap(void);
#endif
static void Pump(void){
    if(gn_phase==N_BOOT){Bootstrap();return;}
    if(gn_phase<=N_OFF||gn_phase==N_FAILED)return;
    u16 now=Now();
    /* UART work is bounded; a held response is never overwritten by RX. */
    for(u16 budget=0;budget<300;++budget){
        if(gn_reply)um_flow(&serial,0);else GnUartFlow(&serial);
        um_poll(&serial,now,8);
        if(!gn_reply&&!serial.length){s16 b=GnUartRead();if(b>=0){u8 n=um_byte(&serial,b);if(n){gn_reply=n;gn_last_reply=now;}}}
        if(gn_reply&&!serial.length)break;
    }
    if(gn_reply)um_flow(&serial,0);
    if(serial.phase==UM_FAULT){Fail(1);return;}
    if(serial.pending&&!serial.length&&(u16)(now-net_since)>=250){
        serial.pending=0;--serial.tag;serial.rx.count=serial.rx.flags=0;
        SendOperation(gn_operation);GAME_METRIC(++link_retries);
    }
    /* Match/transfer can legitimately take much longer than a gameplay wait. */
    if((u16)(now-gn_last_reply)>30000)Fail(2);
}
#if !defined(__AVR__) || GAUNTLET_C_REFERENCE
static u32 StateAddress(u16 at){
    at-=16;
    u32 base=at<7680?4128UL:at<11904?4160UL:at<30336?68800UL:89664UL;
    return base+at;
}
#else
extern u32 StateAddress(u16 at);
#endif
static void Blank(void){
    /* No scanout during cold SD work: even a one-line blank would push the
     * raster's 29-register context on top of the deepest filesystem call. */
    s240_enabled=0;SetRenderingParameters(36,0);s240_busy=0;
    u8 frame=(u8)GetVsyncCounter();while((u8)GetVsyncCounter()==frame);
}
/* Cold baseline/codec work runs in LinkService, never below LinkTick's
 * saved registers. The panorama is reconstructible and supplies both buffers. */
#include "join-codec.inc"
static void JoinBegin(void){
    link_state=2;gn_offset=0;input_latched=0;gn_prefix=NET_DELAY;gn_control=1;
    ApuSilence();SpeechEnabled=0;gn_phase=N_PREPARE;
}
static u8 JoinRead(void){
    u8 *v=serial.rx.data;
    if(!gn_offset){
        if(memcmp_P(v+3,state_magic,4)||v[7]>=101)return 0;
        gn_size=v[10]|((u16)v[11]<<8);gn_crc=v[12]|((u16)v[13]<<8);
        if(gn_size<32||gn_size>NET_STATE_MAX||(gn_size&15))return 0;
        u8 level=v[7];u16 crc=v[8]|((u16)v[9]<<8);
        Blank();
        if(!LinkLoadLevel(level,crc)||!JoinBaseline())return 0;
        LinkJoinScreen();
    }else JoinStreamWrite(gn_offset,v+3,16);
    return 1;
}
static void JoinWrite(void){JoinStreamRead(gn_offset,net_body+5,16);}
static u8 JoinAdvance(void){
    gn_offset+=16;
    if(!(gn_offset&255))LinkJoinProgress(gn_offset/(gn_size/99+1));
    return gn_offset==gn_size;
}
static void DropSample(void){
    if(gn_prefix)--gn_prefix;
    else if(input_latched){--input_latched;local_input[0]=local_input[1];local_input[1]=local_input[2];}
}
#if !defined(__AVR__) || GAUNTLET_C_REFERENCE
static void SendOperation(u8 op){
    u8 n=0;
    switch(op){
    case UM_NAME_FORMAT:net_body[3]=UM_NAME_UPPERCASE;net_body[4]=' ';n=2;break;
    case UM_START:
        memcpy_P(net_body+3,PSTR("GAUNTLET"),8);
        {u32 compat=GAUNTLET_NET_COMPAT;memcpy(net_body+11,&compat,4);}
        memset(net_body+15,0,4);net_body[19]=1;net_body[20]=2;net_body[21]=0x10|UM_DEFER|2;net_body[22]=NET_DELAY;net_body[23]=0;
        n=21;break;
    case UM_EXCHANGE:{u16 pad=local_input[input_latched-1];net_body[3]=pad;net_body[4]=pad>>8;n=2;}break;
    case UM_JOIN:
        if(gn_phase==N_CAPS)break;
        net_body[3]=gn_offset;net_body[4]=gn_offset>>8;
        if(gn_phase==N_JOIN_DATA){if(!view_player)JoinWrite();n=view_player?2:18;}
        else{
            net_body[3]=gn_phase==N_JOIN_BEGIN?254:255;net_body[4]=255;
            net_body[5]=gn_size;net_body[6]=gn_size>>8;n=4;
        }break;
    case UM_DISPLAY_NAME:net_body[3]=view_player^1;net_body[4]=13;n=2;break;
    case UM_BARRIER:net_body[3]=254;n=1;break;
    }
    Request(op,n);
}
#endif
void LinkInit(void){
    /* Reset volatile module/session state when returning to the title. */
    PORTD&=(u8)~_BV(PD3);DDRD|=_BV(PD3);
    GnUartStop();memset(&serial,0,sizeof serial);memset(local_input,0,sizeof local_input);gn_phase=N_OFF;
    link_state=link_error=gn_reply=input_latched=gn_control=0;link_frame=0;GAME_METRIC(link_retries=0);
    view_player=0;
}
void LinkResume(void){gn_last_reply=Now();}
u8 LinkMenuTick(void){return 0;}
/* Main calls this before entering LinkTick: SD/graphics paths must not retain
 * the input handler's register-save frame on the AVR's small hardware stack. */
void LinkService(void){
    if(gn_phase==N_PREPARE){
        gn_size=65535;
        if(!view_player){
            Blank();if(player_count==1){if(SAVE_WAITING)player_count=2;else PlayerJoin();}MonstersSave();
            if(!JoinBaseline()||!(gn_size=JoinCodec(0))){Fail(3);return;}
            LinkJoinScreen();
        }else LinkJoinProgress(0);
        gn_phase=N_JOIN_BEGIN;
    }else if(gn_phase==N_LOAD){
        if(!JoinRead()){Fail(3);return;}
        gn_offset=16;gn_phase=N_JOIN_DATA;
    }else if(gn_phase==N_REBUILD){
        Blank();
        if(view_player){if(!JoinCodec(1)){Fail(3);return;}MonstersLoad();}
        LinkRebuildWorld();RestorePairLut();SetRenderingParameters(36,1);
        gn_phase=N_READY;
    }else if(gn_phase==N_RESTORE){
        if(!SAVE_WAITING)PlayerJoinClass(gn_hero);Blank();
        if(!LinkVideoRestore()){Fail(3);return;}
        gn_phase=N_NAME;gn_control=0;LinkJoinProgress(99);
    }else return;
    LinkResume();
}
#if defined(__AVR__) && !GAUNTLET_C_REFERENCE
void NetEmulatorHints(void){EmulatorHint(EMU_HINT_UZELINK,0);EmulatorHint(EMU_HINT_ESP8266,1);}
static void Pump(void) __attribute__((used));
static void Fail(u8 code) __attribute__((used));
static u8 Idle(void) __attribute__((used));
static void JoinBegin(void) __attribute__((used));
static u8 JoinRead(void) __attribute__((used));
static void DropSample(void) __attribute__((used));
static void JoinWrite(void) __attribute__((used));
static u16 Now(void) __attribute__((used));
static void Baud(u16 rate) __attribute__((used));
static u8 JoinAdvance(void) __attribute__((used));
asm(".global Pump,Fail,Idle,JoinBegin,JoinRead,JoinWrite,DropSample,Now,Baud,JoinAdvance");
#else
u8 LinkTick(u16 *p0,u16 *p1){
    /* A second local controller takes precedence over background advertising. */
    if(!link_state&&player_count==2&&gn_phase!=N_OFF&&gn_phase!=N_FAILED){
        LinkInit();gn_phase=N_FAILED;
    }
    if(gn_phase==N_OFF){
        if(!gauntlet_online||player_count!=1||gauntlet_demo)return !SAVE_WAITING;
        gn_hero=player_class;net_boot=0;net_position=net_matched=net_ready=0;gn_phase=N_BOOT;net_since=gn_last_reply=Now();
        EmulatorHint(EMU_HINT_UZELINK,0);EmulatorHint(EMU_HINT_ESP8266,1);
        DDRD&=(u8)~_BV(PD3);PORTA|=_BV(PA6);DDRA|=_BV(PA6);Baud(372);
    }
    Pump();
    if(gn_phase==N_FAILED)return link_state==0;
    if(gn_phase==N_ENTRY&&serial.phase==UM_READY){gn_phase=N_FORMAT;gn_reply=0;}
    if(gn_reply&&!serial.length){
        u8 *v=serial.rx.data,n=gn_reply,status=v[2]&~UM_OOB;
        gn_reply=0;
        if(n<3||v[0]!=UM_REPLY){Fail(3);return 0;}
        if(status==UM_JOINING&&gn_phase==N_INPUT&&n==4&&v[3]==(view_player?2:1))JoinBegin();
        else if(!status&&n==3){
            /* A missing display name must not hold the world paused. */
            if(gn_phase==N_NAME){LinkJoined(0,0);gn_phase=N_BARRIER;}
        }
        else if(status!=UM_OK){Fail(3);return 0;}
        else switch(gn_phase){
        case N_FORMAT:gn_phase=N_CAPS;break;
        case N_CAPS:if(n!=7||v[3]!=2||v[4]!=16){Fail(3);return 0;}gn_phase=N_START;break;
        case N_MATCH:
            if(n!=10||(v[3]!=1&&v[3]!=2)||(v[4]!=1&&v[4]!=3)||v[5]!=2){Fail(3);return 0;}
            view_player=v[3]>>1;
            if(SAVE_WAITING&&view_player){Fail(3);return 0;}
            link_state=v[4]==1?0:2;gn_prefix=NET_DELAY;gn_phase=N_READY;break;
        case N_INPUT:{
            if(n!=7){Fail(3);return 0;}
            u16 a=v[3]|((u16)v[4]<<8),b=v[5]|((u16)v[6]<<8);
            DropSample();++link_frame;gn_phase=N_READY;
            if(!link_state)return !SAVE_WAITING;
            if(gn_control){
                if(b&0x4000){gn_hero=(b>>12)&3;gn_phase=N_RESTORE;}
                return 0;
            }
            *p0=a&4095;*p1=b&4095;um_flow(&serial,0);return !SAVE_WAITING;
        }
        case N_JOIN_BEGIN:gn_phase=N_JOIN_DATA;break;
        case N_JOIN_DATA:
            if((view_player&&n!=19)||(!view_player&&n!=3)){Fail(3);return 0;}
            if(view_player&&!gn_offset){gn_phase=N_LOAD;return 0;}
            if(view_player&&!JoinRead()){Fail(3);return 0;}
            if(JoinAdvance())gn_phase=N_JOIN_FINISH;
            break;
        case N_JOIN_FINISH:gn_phase=N_REBUILD;return 0;
        case N_NAME:
            if(n>=5&&v[3]==(view_player^1)&&v[4]<=13&&n==5+v[4])LinkJoined(v+5,v[4]);
            gn_phase=N_BARRIER;break;
        case N_BARRIER:SAVE_JOINED();link_state=3;gn_phase=N_READY;LinkResume();break;
        default:Fail(3);return 0;
        }
    }
    if(!Idle())return link_state<2&&!SAVE_WAITING;
    if(gn_phase==N_READY){
        if(input_latched>=3){Fail(3);return 0;}
        local_input[input_latched++]=gn_control?(view_player?(0x4000|((u16)gn_hero<<12)):0):*p0;
        gn_phase=N_INPUT;
    }
    static const u8 ops[] PROGMEM={0,0,0,UM_NAME_FORMAT,UM_JOIN,UM_START,UM_POLL,0,UM_EXCHANGE,
                                  UM_JOIN,UM_JOIN,UM_JOIN,UM_DISPLAY_NAME,UM_BARRIER};
    if(gn_phase<N_FAILED){u8 op=pgm_read_byte(ops+gn_phase);if(op)SendOperation(op);}
    if(gn_phase==N_START)gn_phase=N_MATCH;
    return link_state<2&&!SAVE_WAITING;
}

#endif
