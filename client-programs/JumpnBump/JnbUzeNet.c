/* UART-v4 native arena client. Room owns physics, bots and scoring; every
 * cartridge is an equal input/display client, including the first arrival. */
#include "JnbUzeNet.h"
#define JNB_GAME_TYPES_ONLY
#include "JumpnBump.h"
#include "un_minimal.h"
#if JNB_ALL_ASM
/* The native QUIT routine shares this byte with the transport importer. */
extern u8 um_session_reusable;
static inline void um_reconnect(UnMinimal *serial,u16 now,u8 tail,u8 hardware){
    u8 reuse=um_session_reusable;um_session_reusable=0;
    um_start(serial,now,tail,hardware);
    if(reuse && tail && tail<=55 && (unsigned)tail+hardware<=253)serial->phase=UM_READY;
}
#else
#include "un_cancel.h"
#endif
#include "network/jnb_stream.h"
#include "network/jnb_net_memory.h"
#include "audio/jnb_edge_cache.h"
#include <string.h>
#if JNB_AUDIO
#include "audio/JnbAudio.h"
#endif
#define CHANNEL 0xcbu
#define SNAPSHOT_BYTES 36u
#ifndef JNB_EARLY_INPUT
#define JNB_EARLY_INPUT 0
#endif
typedef struct {
    UnMinimal serial;
    u8 request[26],world[SNAPSHOT_BYTES],pads[4],age[4];
    u16 sent,epoch,lobby_at;
    u8 stream,capture_mask,slot;
    u8 op,phase,pending,started,want_start,loaded,finished;
    u8 tx,offset,length,rx,turn,configured,changed;
} __attribute__((may_alias)) JnbOnline;
#ifdef __AVR__
#include <stddef.h>
typedef char online_fixture_layout[(sizeof(JnbOnline)==JNB_NET_STATE_BYTES &&
    offsetof(JnbOnline,world)==JNB_NET_WORLD_OFFSET && offsetof(JnbOnline,pads)==JNB_NET_PADS_OFFSET &&
    offsetof(JnbOnline,epoch)==JNB_NET_EPOCH_OFFSET && offsetof(JnbOnline,stream)==JNB_NET_STREAM_OFFSET &&
    offsetof(JnbOnline,capture_mask)==JNB_NET_CAPTURE_OFFSET && offsetof(JnbOnline,phase)==JNB_NET_PHASE_OFFSET &&
    offsetof(JnbOnline,started)==JNB_NET_STARTED_OFFSET && offsetof(JnbOnline,loaded)==JNB_NET_LOADED_OFFSET &&
    offsetof(JnbOnline,configured)==JNB_NET_CONFIGURED_OFFSET)?1:-1];
typedef char apply_world_constants[(JNB_MAX_X_Q==21567 &&
    JNB_WORLD_H*JNB_FP_ONE==17408 && SPRING_FRAMES==6 &&
    ANIM_DEAD==6 && ANIM_JUMP==2 && STATE_DEAD==4 && STATE_IN_WATER==2 &&
    SFX_DEATH==2 && SFX_SPLASH==4 && SFX_JUMP==0 && SFX_SPRING==3)?1:-1];
#endif
typedef char net_store_fits[(sizeof(JnbOnline)<256)?1:-1];
#if JNB_MODE18 && !defined(JNB_NET_TEST)
#if !M18_LOADING_RASTER
#error Online tile scratch requires M18_LOADING_RASTER
#endif
#include <spiram.h>
#include "rcproam_spivram_mode.h"
/* The compositor and UART service never run concurrently. Preserve the
 * transport in unused SPI RAM and borrow tile scratch under the loading gate.
 * This leaves room for the AVR stack without reducing the 36-tile budget. */
#define net (*(JnbOnline *)(void *)rcproam_vm_ram_tiles)
typedef char net_scratch_fits[(sizeof(JnbOnline)<=sizeof rcproam_vm_ram_tiles)?1:-1];
typedef char online_store_before_audio[(JNB_NET_STORE+sizeof net<=0xd100u)?1:-1];
typedef char online_backup_before_edges[(JNB_NET_TILE_BACKUP+sizeof net<=JNB_EDGE_CACHE_BASE)?1:-1];
static void net_load(void){
    SpiRamReadInto(0,JNB_NET_STORE,&net,sizeof net);
}
static void net_save(void){
    SpiRamWriteFrom(0,JNB_NET_STORE,&net,sizeof net);
}
#else
static JnbOnline net;
static void net_load(void){}
static void net_save(void){}
#endif
static u8 run,changed,last_menu_pad;
#define JNB_STATS_STORE 0xd0c4u
#if !defined(__AVR__) || defined(JNB_NET_TEST)
static u8 stats_text[48];
#endif
static u8 capture_pending; /* capture, age advance, UART work, complete-frame input permission */
#if defined(__AVR__) && JNB_ASM_GAME && !defined(JNB_NET_TEST)
u8 JnbExpandPads(u16 packed,u8 out[4]);
typedef char pad_expansion_bits[(BTN_LEFT==64 && BTN_RIGHT==128 && BTN_UP==16)?1:-1];
#endif
#if JNB_EARLY_INPUT
static u16 input_epoch;
#if defined(__AVR__) && JNB_ASM_GAME && !defined(JNB_NET_TEST)
u8 JnbQueueInput(u8 pad,u8 local_mask,u16 epoch);
#else
u8 JnbNetTxFree(void);
#endif
#endif
/* Place diagnostics before the renderer's aligned common storage, avoiding
 * padding that would consume the existing AVR stack reserve. */
u16 jnb_net_tx_frames __attribute__((section(".bss.arena_counters")));
u16 jnb_net_rx_updates[4] __attribute__((section(".bss.arena_counters")));

u8 jnb_un_active,jnb_un_seed=1,jnb_un_network_mask,jnb_un_local_mask,jnb_un_stage;
u8 jnb_un_error __attribute__((section(".bss.arena_counters"))); /* source line of the first failed protocol check in this build */
#ifndef JNB_NET_TEST
#include <avr/io.h>
#include <util/atomic.h>
s8 UartSendChar(u8);
s16 UartReadChar(void);
u8 UartUnreadCount(void);
void InitUartRxBuffer(void);
void InitUartTxBuffer(void);
#if !JNB_ALL_ASM
u8 um_write(u8 b){return UartSendChar(b)==0;}
#endif
u16 JnbNetTime(void){
    /* The kernel reads this 16-bit counter with two LDS instructions. An
     * intervening field interrupt can make a timeout jump forward/backward. */
    u16 fields;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){fields=GetVsyncCounter();}
    return fields*17u;
}
s16 JnbNetRead(void){return UartReadChar();}
u8 JnbNetFree(void){return UART_RX_BUFFER_SIZE-1u-UartUnreadCount();}
#if JNB_EARLY_INPUT && !JNB_ASM_GAME
u8 JnbNetTxFree(void){
    extern volatile u8 uart_tx_head,uart_tx_tail;
    return (uart_tx_tail-uart_tx_head-1u)&(UART_TX_BUFFER_SIZE-1u);
}
#endif
void JnbNetBegin(void){
    InitUartRxBuffer();InitUartTxBuffer();
    UCSR0A=_BV(U2X0);UBRR0H=0;UBRR0L=61;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);UCSR0B=_BV(RXEN0)|_BV(TXEN0);
    PORTD|=_BV(PD3);DDRD&=(u8)~_BV(PD3);
}
#endif
static void fail_at(u8 site){jnb_un_error=site;um_flow(&net.serial,0);jnb_un_stage=JNB_NET_ERROR;}
#define fail() fail_at((u8)__LINE__)
void JnbUzeNet_Title(void){
    jnb_un_active=0;jnb_un_stage=JNB_NET_TITLE_LOCAL;last_menu_pad=0;jnb_un_error=0;
    JnbInitGame();
#if defined(__AVR__) && !defined(JNB_NET_TEST)
    extern u8 jnb_ui_menu,jnb_ui_owner,jnb_ui_row,jnb_chat_flags,jnb_chat_stamp;
    jnb_ui_menu=jnb_ui_owner=jnb_ui_row=jnb_chat_flags=jnb_chat_stamp=0;
#endif
    run=changed=capture_pending=0;jnb_un_network_mask=jnb_un_local_mask=0;
}
static void stats_write(u8 slot,const u8 *text){
#if defined(__AVR__) && !defined(JNB_NET_TEST)
    SpiRamWriteFrom(0,JNB_STATS_STORE+12u*slot,(void *)text,12);
#else
    memcpy(stats_text+12u*slot,text,12);
#endif
}
void JnbUzeNet_Init(void){
    memset(&net,0,sizeof net);jnb_un_active=1;jnb_un_stage=JNB_NET_CONNECT;jnb_un_error=0;
    jnb_un_network_mask=jnb_un_local_mask=0;
    JnbNetBegin();um_reconnect(&net.serial,JnbNetTime(),7,2);
    run=changed=capture_pending=0;
    memset(net.request,'0',12);net.request[3]=' ';net.request[4]='K';net.request[5]='P';net.request[6]='H';
    for(u8 slot=0;slot<4;slot++)stats_write(slot,net.request);
    jnb_net_tx_frames=0;memset(jnb_net_rx_updates,0,sizeof jnb_net_rx_updates);net_save();
}
#if !JNB_ALL_ASM
void JnbUzeNet_Leave(void){
    net_load();
#ifndef JNB_NET_TEST
    if(UM_CANCEL_WAIT(&net.serial,JnbNetFree(),JnbNetRead(),JnbNetTime(),WaitVsync(1))){jnb_un_active=0;run=0;net_save();return;}
#endif
    um_abort(&net.serial);
#ifndef JNB_NET_TEST
    PORTD&=(u8)~_BV(PD3);DDRD|=_BV(PD3);WaitVsync(2);DDRD&=(u8)~_BV(PD3);
#endif
    fail();jnb_un_active=0;run=0;net_save();
}
#endif

static void request(u8 op,u8 n){
    net.request[2]=op;
    if(um_request(&net.serial,net.request,n)){
        net.op=op;net.sent=net.serial.since=JnbNetTime();
    }
}
static __attribute__((noinline)) void roster(u8 mask,u8 phase,u16 epoch){
    if(!mask || mask>15 || phase>2){fail();return;}
    if(epoch!=net.epoch){
        net.epoch=epoch;net.loaded=net.finished=net.changed=0;
        memset(net.pads,0,4);memset(net.age,0,4);
        net.stream=net.capture_mask=0;
    }
    jnb_un_network_mask=mask;net.phase=phase;
    if(phase==2){net.started=1;jnb_un_stage=JNB_NET_PLAY;}
    else if(phase==1 || net.started)jnb_un_stage=JNB_NET_SYNC;
    else jnb_un_stage=JNB_NET_WAIT;
}
static void apply_mask(u8 mask){
#if defined(__AVR__) && JNB_ASM_GAME && !defined(JNB_STREAM_REFERENCE)
    const u8 result=JnbApplyWorld(player,net.world,net.epoch,mask);
    if(result==2 || result==3){fail();return;}
    if(result==1)net.changed=net.loaded=1;
#else
    if(((u16)net.world[0]|((u16)net.world[1]<<8))!=net.epoch)return;
    if(net.world[3]>=SPRING_FRAMES){fail();return;}
    for(u8 i=0;i<4;i++){
        if(!(mask&(1u<<i)))continue;
        const u8 *v=net.world+4+8*i;s16 x,y;memcpy(&x,v,2);memcpy(&y,v+2,2);
        /* Physics clamps X by its whole pixel, retaining a fractional tail.
         * Jumps/stomps may take Y above the screen; the renderer clips all
         * negative Q10.6 positions safely. Do not reject those valid worlds. */
        if(x<0 || x>JNB_MAX_X_Q ||
           y>JNB_WORLD_H*JNB_FP_ONE ||
           (v[6]&7u)>ANIM_DEAD || (v[6]>>4)>3u){fail();return;}
    }
    for(u8 i=0;i<4;i++){
        if(!(mask&(1u<<i)))continue;
        player_t *p=&player[i];const u8 *v=net.world+4+8*i;
#if JNB_AUDIO
        if(!(p->state&STATE_DEAD) && (v[5]&STATE_DEAD))JnbAudioSfx(SFX_DEATH);
        else if(!(p->state&STATE_IN_WATER) && (v[5]&STATE_IN_WATER))JnbAudioSfx(SFX_SPLASH);
        else if((p->anim&7)!=ANIM_JUMP && (v[6]&7)==ANIM_JUMP)JnbAudioSfx(SFX_JUMP);
#endif
        memcpy(&p->x,v,4);
        p->bumps=v[4];p->state=v[5];p->anim=v[6];p->anim_tick=v[7];
    }
#if JNB_AUDIO
    if(jnb_spring_frame!=net.world[3] && !net.world[3])JnbAudioSfx(SFX_SPRING);
#endif
    jnb_frame_counter=net.world[2];jnb_spring_frame=net.world[3];net.changed=1;net.loaded=1;
#endif
}
static void stream_frame(u8 n){
    u8 *v=net.serial.rx.data;u16 epoch=v[1]|((u16)v[2]<<8);
    if(n==14 && v[3]==255){
        roster(v[4],v[6],epoch);net.pending=v[5];return;
    }
    if(!net.stream || epoch!=net.epoch)return;
    if(n==17 && v[3]==254){
        if(v[4]>=4){fail();return;}
        stats_write(v[4],v+5);return;
    }
    if(n!=3 && n!=4 && n!=14 && n!=25){fail();return;}
    if(n==4){net.stream=0;net.lobby_at=JnbNetTime()-250u;if(v[3]!=3)fail();return;}
    for(u8 at=3;at<n;at+=11){
        const u8 *record=v+at;u8 car=record[0];
        if(car>=4){fail();return;}

        if(!jnb_stream_unpack(net.world+4u+8u*car,record)){fail();return;}
        net.world[0]=net.epoch;net.world[1]=net.epoch>>8;
        net.world[2]=record[10];net.world[3]=record[5]>>4;apply_mask(1u<<car);
        jnb_net_rx_updates[car]++;
    }
}
static void accept(u8 n){
    u8 *v=net.serial.rx.data;u8 op=net.op;
    if(v[0]==UN_SNAPSHOT_FRAME){stream_frame(n);return;}
    if(n<3 || v[0]!=UM_REPLY || (v[2]&(UM_ERROR|UM_REPAIR))){fail();return;}
    net.op=0;if(!(v[2]&UM_OK))return;
    if(op==UM_START || op==UM_POLL){
        if(n!=10 || !v[3] || (v[3]&(v[3]-1u)) || !(v[3]&v[4]) || v[5]!=1){fail();return;}
        jnb_un_local_mask=v[3];jnb_un_seed=v[6];roster(v[4],0,0);
    }else if(op==UM_LOBBY){
        if(n!=9 || v[4]>15 || (v[3]&v[4])){fail();return;}
        u8 action=net.request[3];
        roster(v[3],v[5],(u16)v[7]|((u16)v[8]<<8));net.pending=v[4];
        if(action==2)net.loaded=2;
        if(action==3)net.finished=1;
    }else if(op==UM_SNAPSHOT_STREAM){net.stream=net.request[3];
    }else if(op==UM_CHAT_READ || op==UM_CHAT_NEXT){
#if defined(__AVR__) && !defined(JNB_NET_TEST)
        extern void JnbChatReceive(u8 n);
        extern u8 jnb_chat_flags;
        if(n>3){
            if(n<9 || !(v[4]&jnb_un_local_mask)){fail();return;}
            if(!v[5])JnbChatReceive(n);
            else jnb_chat_flags|=64u; /* Consume unknown game channels without displaying them. */
        }
#endif
    }
    else fail();
}
static void service(u16 pad){
    if(jnb_un_stage==JNB_NET_ERROR)return;
    if(pad&BTN_START)net.want_start=1;
    u16 now=JnbNetTime();um_flow(&net.serial,JnbNetFree());um_poll(&net.serial,now,32);
    for(u8 budget=64;budget--;){
        s16 b=JnbNetRead();if(b<0)break;
        u8 n=um_byte(&net.serial,(u8)b);if(n)accept(n);
        if(jnb_un_stage==JNB_NET_ERROR)return;
        if(!(budget&7u))um_flow(&net.serial,JnbNetFree());
    }
    um_flow(&net.serial,JnbNetFree());
    if(net.serial.phase==UM_FAULT){fail();return;}
    if(net.serial.pending){
        if((u16)(now-net.sent)>5000u){fail();return;}
        if((u16)(now-net.serial.since)>=250u && um_retry(&net.serial))net.serial.since=now;
        return;
    }
    if(net.serial.length || net.serial.phase!=UM_READY)return;
    if(!jnb_un_local_mask){
        if(!net.configured){
            memcpy(net.request+3,"JNBBOT01",8);memset(net.request+11,0,13);
            net.request[11]=76;net.request[19]=1;net.request[20]=4;net.request[21]=33;
            net.request[15]='J';net.request[16]='B';net.request[17]=2;
            request(UM_START,21);net.configured=1;
        }else request(UM_POLL,0);
        return;
    }
    if(!net.phase || !net.epoch){
        if((u16)(now-net.lobby_at)>=250u){
            net.request[3]=0;net.request[4]=net.epoch;net.request[5]=net.epoch>>8;
            net.lobby_at=now;request(UM_LOBBY,3);
        }
        return;
    }
    if(!net.stream){net.request[3]=1;request(UM_SNAPSHOT_STREAM,1);return;}
#if defined(__AVR__) && !defined(JNB_NET_TEST)
    extern u8 JnbChatOp(void);
    u8 chat_op=JnbChatOp();if(chat_op){request(chat_op,0);return;}
#endif
    if(capture_pending&1u){
        capture_pending&=(u8)~1u;
        memset(net.request+3,0,11);
        net.request[3]=jnb_un_local_mask==1?0:jnb_un_local_mask==2?1:jnb_un_local_mask==4?2:3;
        net.request[10]=net.pads[0];
        um_snapshot(&net.serial,net.request,11,net.epoch);
    }
}
#include "network/jnb_sample.h"
static void sample(u8 pad){
    (void)jnb_net_sample(net.pads,net.age,capture_pending,pad);
    run=jnb_un_stage==JNB_NET_PLAY && !net.pending && !net.finished;
    changed|=net.changed;net.changed=0;
    capture_pending&=(u8)~2u;
}

void JnbUzeNet_Service(u16 pad){
    u16 pressed=pad & ~last_menu_pad;last_menu_pad=pad;
#if defined(__AVR__) && !defined(JNB_NET_TEST)
    extern void JnbUiControl(u8 pressed,u8 held);
    extern u8 jnb_ui_menu;
    JnbUiControl((u8)pressed,(u8)pad);
    if(jnb_ui_menu)pad=0;
#endif
    if(jnb_un_stage>=JNB_NET_TITLE_LOCAL){
        if(pressed&BTN_UP)jnb_un_stage=JNB_NET_TITLE_LOCAL;
        if(pressed&BTN_DOWN)jnb_un_stage=JNB_NET_TITLE_ONLINE;
        if(pressed&BTN_START){
            if(jnb_un_stage==JNB_NET_TITLE_ONLINE)JnbUzeNet_Init();
            else jnb_un_stage=JNB_NET_PLAY;
        }
        return;
    }
    if((jnb_un_stage==JNB_NET_ERROR || jnb_un_stage==JNB_NET_CONNECT) && (pressed&BTN_B)){
        JnbUzeNet_Title();last_menu_pad=pad;return;
    }
    if(jnb_un_stage==JNB_NET_ERROR && (pressed&BTN_START)){JnbUzeNet_Init();return;}
    if(!jnb_un_active)return;
    net_load();sample((u8)pad);service(pressed);
    /* service() may have just selected the next transaction. Queue its bytes
     * now, rather than waiting for another complete compositor/render pass. */
    if(jnb_un_stage!=JNB_NET_ERROR){
        um_poll(&net.serial,JnbNetTime(),32);
    }
    sample((u8)pad);
    net_save();
    u8 busy=net.serial.length || net.serial.pending || net.capture_mask;
    capture_pending=(capture_pending&3u)|(busy?4u:0u);
#if JNB_EARLY_INPUT
    input_epoch=net.epoch;
    if(run && net.stream && net.serial.phase==UM_READY && !busy)capture_pending|=8u;
#endif
}
#if JNB_EARLY_INPUT
/* Single foreground producer, ISR consumer only: reserve the complete
 * escaped input frame before queuing its delimiter. Never touch SPI/live
 * tiles here, or interleave with a partially queued control/stream frame. */
static u8 send_input_now(u8 pad){
#if defined(__AVR__) && JNB_ASM_GAME && !defined(JNB_NET_TEST)
    if(!(capture_pending&8u))return 0;
    return JnbQueueInput(pad,jnb_un_local_mask,input_epoch);
#else
    if(!(capture_pending&8u) || JnbNetTxFree()<17u)return 0;
    UnMinimal packet;
    /* The unused receive bytes hold this temporary fourteen-byte body and
     * CRC; TX metadata begins at byte 28 in the asserted AVR layout. */
    u8 *v=(u8 *)(void *)&packet;
    memset(v+3,0,11);
    v[3]=jnb_un_local_mask==1?0:jnb_un_local_mask==2?1:jnb_un_local_mask==4?2:3;v[10]=pad;
    packet.phase=UM_READY;packet.pending=packet.length=0;
    um_snapshot(&packet,v,11,input_epoch);
    /* Only epoch bytes and CRC can require escaping in this input body. */
    u8 need=17u+((u8)(v[1]-0x7du)<2u)+((u8)(v[2]-0x7du)<2u)+((u8)(v[14]-0x7du)<2u);
    if(JnbNetTxFree()<need)return 0;
    um_poll(&packet,0,32);
    return 1;
#endif
}
#endif
u8 JnbUzeNet_Field(u8 pad,u8 out[4]){
#if defined(__AVR__) && !defined(JNB_NET_TEST)
    extern u8 jnb_ui_menu;
    if(jnb_ui_menu)pad=0;
#endif
    if(!run)return 0;
    capture_pending|=3u;
    u8 compact=0;
    if(pad&BTN_LEFT)compact|=1;
    if(pad&BTN_RIGHT)compact|=2;
    if(pad&(BTN_UP|BTN_B))compact|=4;
    (void)out;
#if JNB_EARLY_INPUT
    if(send_input_now(compact))capture_pending&=(u8)~1u;
#endif
    jnb_net_tx_frames++;
    u8 result=changed;changed=0;return result;
}

/* Preserve the live compositor before borrowing its tile scratch. This lets
 * the idle-window pump drain UART without rebuilding sprites on every poll.
 * SPI ownership is guarded, and the caller reserves at least 16 blank lines. */
void JnbUzeNet_Pump(u16 pad){
#if JNB_MODE18 && !defined(JNB_NET_TEST)
    if(!jnb_un_active || jnb_un_stage!=JNB_NET_PLAY)return;
    if(!(capture_pending&5u) && UartUnreadCount()<8u)return;
    u8 gate=m18_loading_raster;m18_loading_raster=1;
    SpiRamWriteFrom(0,JNB_NET_TILE_BACKUP,rcproam_vm_ram_tiles,sizeof net);
    JnbUzeNet_Service(pad);
#if JNB_AUDIO
    JnbAudioFill();
#endif
    SpiRamReadInto(0,JNB_NET_TILE_BACKUP,rcproam_vm_ram_tiles,sizeof net);
    m18_loading_raster=gate;
#else
    JnbUzeNet_Service(pad);
#endif
}
