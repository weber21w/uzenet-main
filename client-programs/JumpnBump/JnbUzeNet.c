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
#if JNB_AUDIO
/* Slow enough for the line interrupt to take every byte (audio/jnb_stream.h). */
#define JNB_NET_FAST_BAUD 298295UL
#define JNB_NET_FAST_UBRR 11u
#else
#define JNB_NET_FAST_BAUD 115200UL
#define JNB_NET_FAST_UBRR 30u
#endif
#define JNB_NET_FALLBACK_BAUD 115200UL
#define JNB_NET_FALLBACK_UBRR 30u
#if JNB_AUDIO
/* The mixer skips what does not fit, so an update may come in one piece: music
 * waits behind it, and PA7 would hold the music back as well. */
#define JNB_NET_BATCH_CAP 30u
#else
#define JNB_NET_BATCH_CAP 12u
#endif
#define JNB_NET_TAIL 13u
#ifndef JNB_EARLY_INPUT
#define JNB_EARLY_INPUT 0
#endif
/* Reused legacy fields (preserve exact 135-byte SPI layout and offsets):
 * slot: last observed UnMinimal phase (for cold-boot UM_LOW_ACK retry)
 * tx: baud state (0=need cap, 1=wait cap, 2=need 115200, 3=wait 115200, 4=ready)
 * offset: UM_STATUS_TEXT assembled byte count (in net.world[0..27])
 * length: 1 if firmware rejected UM_STATUS_TEXT (do not re-poll)
 * rx: status state (0=normal, 1=fetch fatal UM_STATUS_TEXT, 2=run leave, 3=live connect text)
 * lobby_at: last lobby/status request; while streaming, last word from the module
 * turn: cold-boot UM_LOW_ACK retry counter (0..5), then live status cadence */
typedef struct {
    u16 sent,epoch,lobby_at;
    u8 stream,capture_mask,slot;
    u8 op,phase,pending,started,want_start,loaded,finished;
    u8 tx,offset,length,rx,turn,configured,changed;
} __attribute__((may_alias)) JnbMeta;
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
static __attribute__((noinline)) void net_load(void){
    SpiRamReadInto(0,JNB_NET_STORE,&net,sizeof net);
}
static __attribute__((noinline)) void net_save(void){
    SpiRamWriteFrom(0,JNB_NET_STORE,&net,sizeof net);
}
#else
static JnbOnline net;
static void net_load(void){}
static void net_save(void){}
#endif
static u8 run,changed,last_menu_pad,fast_ubrr;
#define JNB_STATS_STORE 0xd0c4u
#if !defined(__AVR__) || defined(JNB_NET_TEST)
static u8 stats_text[48];
static u8 status_text[29];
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
#include <avr/pgmspace.h>
#include <util/atomic.h>
s8 UartSendChar(u8);
s16 UartReadChar(void);
u8 UartUnreadCount(void);
void InitUartRxBuffer(void);
void InitUartTxBuffer(void);
#if JNB_AUDIO
/* While a frame is partly queued the sync interrupt must not put its music
 * request in the middle. Frame delimiters are never escaped, so each one
 * accepted opens or closes a frame; the flag is up while that is decided. */
#include "audio/jnb_stream.h"
#define JNB_NET_RX_MODE JNB_RX_RAW
#if !JNB_ALL_ASM
u8 jnb_tx_put(u8 b){return UartSendChar(b)==0;}
u8 um_write(u8 b){
    if(b!=0x7Eu)return jnb_tx_put(b);
    u8 open=jnb_tx_busy;jnb_tx_busy=1u;
    u8 sent=jnb_tx_put(b);jnb_tx_busy=open^sent;
    return sent;
}
#endif
#else
#define JNB_NET_RX_MODE 1u
#if !JNB_ALL_ASM
u8 um_write(u8 b){return UartSendChar(b)==0;}
#endif
#endif
u16 JnbNetTime(void){
    /* The kernel reads this 16-bit counter with two LDS instructions. An
     * intervening field interrupt can make a timeout jump forward/backward. */
    u16 fields;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){fields=GetVsyncCounter();}
    return fields*17u;
}
s16 JnbNetRead(void){return UartReadChar();}
u8 JnbNetFree(void){
    return UART_RX_BUFFER_SIZE-1u-UartUnreadCount();
}
#if JNB_EARLY_INPUT && !JNB_ASM_GAME
u8 JnbNetTxFree(void){
    extern volatile u8 uart_tx_head,uart_tx_tail;
    return (uart_tx_tail-uart_tx_head-1u)&(UART_TX_BUFFER_SIZE-1u);
}
#endif
void JnbNetSetBaud(u8 ubrr){
    PORTD|=_BV(PD1);DDRD|=_BV(PD1);
    UCSR0B=0;
    InitUartRxBuffer();InitUartTxBuffer();
    PORTD|=_BV(PD3);DDRD&=(u8)~_BV(PD3);
    UCSR0A=_BV(U2X0);UBRR0H=ubrr?0u:1u;UBRR0L=ubrr?ubrr:116u; /* 298295/115200 fast, 9600 entry */
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    GPIOR2=JNB_NET_RX_MODE;
#if JNB_AUDIO
    jnb_tx_busy=128u;jnb_ask_step=JNB_ASK_BYTES; /* no music requests */
#endif
    if(ubrr)UCSR0B=_BV(RXEN0)|_BV(TXEN0);
}
void JnbNetBegin(void){JnbNetSetBaud(0);}
#else
#ifndef PROGMEM
#define PROGMEM
#endif
#ifndef memcpy_P
#define memcpy_P memcpy
#endif
static void JnbNetSetBaud(u8 ubrr){(void)ubrr;JnbNetBegin();}
#endif
static const u8 jnbStartCfg[21] PROGMEM={ /* "JNBBOT01" compat 76 JB/2 */
    'J','N','B','B','O','T','0','1',76,0,0,0,'J','B',2,0,1,4,33,0,0};
static const u8 jnbZeroStats[12] PROGMEM="000 KPH00000";
/* Precomputed CRC-8/ATM UN_SET_BAUD bodies: 0..6 fast (cap=30 with audio), 7..12 slow (115200). */
static const u8 jnbBaud[13] PROGMEM={
#if JNB_AUDIO
    UN_SET_BAUD,0x37u,0x8du,0x04u,0x00u,JNB_NET_BATCH_CAP,0x27u,
#else
    UN_SET_BAUD,0x00u,0xc2u,0x01u,0x00u,JNB_NET_BATCH_CAP,0xafu,
#endif
    UN_SET_BAUD,0x00u,0xc2u,0x01u,0x00u,0x35u};
static __attribute__((noinline)) void flow_free(void){
#if JNB_AUDIO
    um_flow(&net.serial,UART_RX_BUFFER_SIZE-1u); /* never holds the module back */
#else
    um_flow(&net.serial,JnbNetFree());
#endif
}
static __attribute__((noinline)) void poll_tx(u16 now){
    um_poll(&net.serial,now,32);
}
static void status_draw(u8 len){
#if defined(__AVR__) && !defined(JNB_NET_TEST)
    extern void jnb_text_row_n(u16 sy,const void *text,u8 count);
    u8 saved=((u8 *)&rcproam_vm.spi_base)[2];
    ((u8 *)&rcproam_vm.spi_base)[2]=1u;
    jnb_text_row_n(136u,net.world,(u8)(len|128u));
    ((u8 *)&rcproam_vm.spi_base)[2]=saved;
#else
    if(len>28u)len=28u;
    memcpy(status_text,net.world,len);status_text[len]=0;
#endif
}
static __attribute__((noinline)) void fail_at(u8 code){
    jnb_un_error=code;um_flow(&net.serial,0);jnb_un_stage=JNB_NET_ERROR;net.rx=2u;
}
#define fail() fail_at(2u)
static __attribute__((noinline)) void leave_loaded(void){
    net.rx=0;
    if(net.tx!=4u || jnb_un_error==1u)net.serial.phase=UM_FAULT;
    net_save();JnbUzeNet_Leave();
    if(!um_session_reusable)fast_ubrr=0;
#if JNB_AUDIO && !defined(JNB_NET_TEST)
    JnbAudioCoproc(um_session_reusable?JNB_AUD_CP_LEAVE_WARM:JNB_AUD_CP_LEAVE_COLD,fast_ubrr);
#endif
    jnb_un_active=0;run=0;
}
/* Leave the room and give the module back to the music. The menu's QUIT too. */
void JnbUzeNet_Quit(void){
    if(!jnb_un_active)return;
    net_load();leave_loaded();
}
static __attribute__((noinline)) void start_entry(u16 now){
    um_start(&net.serial,now,JNB_NET_TAIL,2);
}
static __attribute__((noinline)) void clear_common(void){
    jnb_un_error=run=changed=capture_pending=jnb_un_network_mask=jnb_un_local_mask=0;
}
void JnbUzeNet_Title(void){
    jnb_un_active=0;jnb_un_stage=JNB_NET_TITLE_LOCAL;last_menu_pad=0;
    JnbInitGame();
#if defined(__AVR__) && !defined(JNB_NET_TEST)
    extern u8 jnb_ui_menu,jnb_ui_owner,jnb_ui_row,jnb_chat_flags,jnb_chat_stamp;
    jnb_ui_menu=jnb_ui_owner=jnb_ui_row=jnb_chat_flags=jnb_chat_stamp=0;
#endif
    clear_common();
}
static __attribute__((noinline)) void stats_write(u8 slot,const u8 *text){
#if defined(__AVR__) && !defined(JNB_NET_TEST)
    SpiRamWriteFrom(0,JNB_STATS_STORE+12u*slot,(void *)text,12);
#else
    memcpy(stats_text+12u*slot,text,12);
#endif
}
void JnbUzeNet_Init(void){
    u8 reuse=um_session_reusable?fast_ubrr:0u;um_session_reusable=0;
#if JNB_AUDIO && !defined(JNB_NET_TEST)
    JnbAudioCoproc(reuse?JNB_AUD_CP_ONLINE_RDY:JNB_AUD_CP_ENTER_COLD,reuse);
#endif
    memset(&net,0,sizeof net);jnb_un_active=1;jnb_un_stage=JNB_NET_CONNECT;
    clear_common();
    JnbNetSetBaud(reuse);start_entry(JnbNetTime());
    if(reuse){net.serial.phase=UM_READY;net.tx=4u;}
    memcpy_P(net.request,jnbZeroStats,12);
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
    if(jnb_un_stage!=JNB_NET_ERROR)fail();
    jnb_un_active=0;run=0;net_save();
}
#endif

static __attribute__((noinline)) void request(u8 op,u8 n){
    net.request[2]=op;
    if(um_request(&net.serial,net.request,n)){
        net.op=op;net.sent=net.serial.since=JnbNetTime();
    }
}
static __attribute__((noinline,noclone)) void roster_p(JnbMeta *m,u8 mask,u8 phase,u16 epoch){
    if((u8)(mask-1u)>=15u || phase>2){fail();return;}
    if(epoch!=m->epoch){
        m->epoch=epoch;m->loaded=m->changed=0;
        memset(net.pads,0,8);
        m->stream=0;
    }
    jnb_un_network_mask=mask;m->phase=phase;
    if(phase==2){m->started=1;jnb_un_stage=JNB_NET_PLAY;}
    else if(phase==1 || m->started)jnb_un_stage=JNB_NET_SYNC;
    else jnb_un_stage=JNB_NET_WAIT;
}
static inline void roster(u8 mask,u8 phase,u16 epoch){
    roster_p((JnbMeta *)(void *)&net.sent,mask,phase,epoch);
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
static __attribute__((noinline,noclone)) void stream_frame_p(JnbMeta *m,u8 n){
    u8 *v=net.serial.rx.data;u16 epoch=v[1]|((u16)v[2]<<8);
    if(n==14 && v[3]==255){
        roster_p(m,v[4],v[6],epoch);m->pending=v[5];return;
    }
    if(!m->stream || epoch!=m->epoch)return;
    if(n==17 && v[3]==254){
        if(v[4]>=4){fail();return;}
        stats_write(v[4],v+5);return;
    }
    if(n!=3 && n!=4 && n!=14 && n!=25){fail();return;}
    if(n==4){m->stream=0;m->lobby_at=JnbNetTime()-250u;if(v[3]!=3)fail();return;}
    for(u8 at=3;at<n;at+=11){
        const u8 *record=v+at;u8 car=record[0];
        if(car>=4 || !jnb_stream_unpack(net.world+4u+(u8)(car<<3),record)){fail();return;}
        net.world[0]=m->epoch;net.world[1]=m->epoch>>8;
        net.world[2]=record[10];net.world[3]=record[5]>>4;apply_mask((u8)(1u<<car));
        jnb_net_rx_updates[car]++;
    }
}
static inline void stream_frame(u8 n){stream_frame_p((JnbMeta *)(void *)&net.sent,n);}
static __attribute__((noinline,noclone)) void accept_p(JnbMeta *m,u8 n){
    u8 *v=net.serial.rx.data;u8 op=m->op;
    if(m->tx==1u || m->tx==3u){
        if(v[0]==UN_SET_BAUD_REPLY && n==6u && v[5]<=JNB_NET_BATCH_CAP){
            um_flow(&net.serial,0);
#ifndef JNB_NET_TEST
            WaitVsync(2);
#endif
            fast_ubrr=(m->tx==1u)?JNB_NET_FAST_UBRR:JNB_NET_FALLBACK_UBRR;
            JnbNetSetBaud(fast_ubrr);m->tx=4u;m->turn=0;
#if JNB_AUDIO && !defined(JNB_NET_TEST)
            JnbAudioCoproc(JNB_AUD_CP_ONLINE_RDY,fast_ubrr);
#endif
            m->lobby_at=(u16)(JnbNetTime()-100u);
        }else if(v[0]==UN_ERROR){
            if(v[1]==UN_SET_BAUD && m->tx==1u)m->tx=2u;
            else fail_at(1u);
        }
        return;
    }
    if(v[0]==UN_SNAPSHOT_FRAME){stream_frame_p(m,n);return;}
    if(n<3 || v[0]!=UM_REPLY){fail();return;}
    if(v[2]&(UM_ERROR|UM_REPAIR)){
        m->op=0;m->offset=0;
        if(op==UM_STATUS_TEXT){
            if(m->rx!=1u){m->rx=0;m->length=1u;return;}
        }else if(!m->length){
            m->rx=1u;return;
        }
        fail_at(3u);return;
    }
    m->op=0;if(!(v[2]&UM_OK))return;
    if(op==UM_STATUS_TEXT){
        u8 total=v[5]>28u?28u:v[5];
        if(n>=7u && v[6]==m->offset){
            u8 *src=v+7u,*dst=net.world+m->offset,rem=(u8)(n-7u);
            while(rem-- && m->offset<total){
                u8 c=*src++;
                if(c=='\n')c=' ';
                else if((u8)(c-'a')<26u)c=(u8)(c-32u);
                *dst++=c;m->offset++;
            }
            if(n>7u && m->offset<total)return;
        }
        if(m->rx==1u)fail_at(3u);
        else m->rx=0;
        if(m->offset)status_draw(m->offset);
        m->offset=0;return;
    }
    if(op==UM_START || op==UM_POLL){
        u8 lm=v[3];
        if(n!=10 || !lm || (u8)(lm&(u8)(lm-1u)) || !(lm&v[4]) || v[5]!=1){fail();return;}
        jnb_un_local_mask=lm;jnb_un_seed=v[6];
        m->lobby_at=(u16)(JnbNetTime()-250u);
        roster_p(m,v[4],0,0);
    }else if(op==UM_LOBBY){
        if(n!=9 || v[4]>15 || (v[3]&v[4])){fail();return;}
        roster_p(m,v[3],v[5],(u16)v[7]|((u16)v[8]<<8));m->pending=v[4];
    }else if(op==UM_SNAPSHOT_STREAM){m->stream=net.request[3];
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
static inline void accept(u8 n){ /* tests only */
    accept_p((JnbMeta *)(void *)&net.sent,n);
    if(net.stream)net.lobby_at=JnbNetTime();
}
static __attribute__((noinline,noclone)) void service_p(JnbMeta *m){
    if(jnb_un_stage==JNB_NET_ERROR)return;
    u16 now=JnbNetTime();
    flow_free();poll_tx(now);
    if(net.serial.phase==UM_FAULT){
        if(!m->tx && m->slot==UM_LOW_ACK && m->turn<5u){
            m->turn++;JnbNetSetBaud(0);start_entry(now);return;
        }
        fail_at(1u);return;
    }
    m->slot=net.serial.phase;
#ifndef JNB_NET_TEST
    if(net.serial.phase>=UM_ENTRY)UCSR0B=_BV(RXEN0)|_BV(TXEN0);
#endif
    for(u8 budget=64;budget--;){
        s16 b=JnbNetRead();if(b<0)break;
        u8 n=um_byte(&net.serial,(u8)b);
        if(n){accept_p(m,n);if(m->stream)m->lobby_at=now;}
        if(jnb_un_stage==JNB_NET_ERROR)return;
        if(!(budget&7u))flow_free();
    }
    flow_free();
    /* The module reports at least once a second while a stream runs. Nothing
     * else notices its silence while the menu is open: that stops the chat
     * poll, and no other request is made during play. */
    u16 since=now;
    if(m->stream)since=m->lobby_at;
    if(net.serial.pending)since=m->sent;
    if((u16)(now-since)>5000u){fail_at(1u);return;}
    if(net.serial.pending){
        if((u16)(now-net.serial.since)>=250u && um_retry(&net.serial))net.serial.since=now;
        return;
    }
    if(net.serial.length || net.serial.phase!=UM_READY)return;
    if(m->rx==1u || m->rx==3u){
        net.request[3]=28u;net.request[4]=2u;net.request[5]=UM_TXT_WAIT_PLAYER;net.request[6]=m->offset;
        request(UM_STATUS_TEXT,4u);return;
    }
    if(!jnb_un_local_mask){
        if(m->tx!=4u){
            u8 fb=(m->tx==2u);u8 len=fb?6u:7u;
            memcpy_P(net.request,jnbBaud+(fb?7u:0u),len);
            net.serial.tx=net.request;net.serial.length=len;
            net.serial.pending=3u;net.serial.pos=0;
            m->tx=(u8)(m->tx+1u);m->sent=net.serial.since=now;
        }else if(!m->configured){
            memcpy_P(net.request+3,jnbStartCfg,21u);
            request(UM_START,21u);m->configured=1u;m->lobby_at=now;
        }else if((u16)(now-m->lobby_at)>=100u){
            m->lobby_at=now;
            if(!m->length && (++m->turn&3u)==0u){m->offset=0;m->rx=3u;return;}
            request(UM_POLL,0);
        }
        return;
    }
    if(!m->phase || !m->epoch){
        if((u16)(now-m->lobby_at)>=250u){
            net.request[3]=0;net.request[4]=m->epoch;net.request[5]=m->epoch>>8;
            m->lobby_at=now;request(UM_LOBBY,3);
        }
        return;
    }
    if(!m->stream){net.request[3]=1;request(UM_SNAPSHOT_STREAM,1);return;}
#if defined(__AVR__) && !defined(JNB_NET_TEST)
    extern u8 JnbChatOp(void);
    u8 chat_op=JnbChatOp();if(chat_op){request(chat_op,0);return;}
#endif
    if(capture_pending&1u){
        capture_pending&=(u8)~1u;
        memset(net.request+3,0,11);
        net.request[3]=(jnb_un_local_mask==8u)?3u:(u8)(jnb_un_local_mask>>1);
        net.request[10]=net.pads[0];
        um_snapshot(&net.serial,net.request,11,m->epoch);
        return;
    }
}
static inline void service(void){service_p((JnbMeta *)(void *)&net.sent);}
#include "network/jnb_sample.h"
static void sample(u8 pad){
    (void)jnb_net_sample(net.pads,net.age,capture_pending,pad);
    run=jnb_un_stage==JNB_NET_PLAY && !net.pending;
    changed|=net.changed;net.changed=0;
    capture_pending&=(u8)~2u;
}

void JnbUzeNet_Service(u16 pad){
    u8 p8=(u8)pad;
    u8 pressed=(u8)(p8 & (u8)~last_menu_pad);last_menu_pad=p8;
#if defined(__AVR__) && !defined(JNB_NET_TEST)
    extern void JnbUiControl(u8 pressed,u8 held);
    extern u8 jnb_ui_menu;
    JnbUiControl(pressed,p8);
    if(jnb_ui_menu)p8=0;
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
    if(jnb_un_stage!=JNB_NET_PLAY && (pressed&BTN_B)){
        JnbUzeNet_Quit();JnbUzeNet_Title();last_menu_pad=p8;return;
    }
    if(jnb_un_stage==JNB_NET_ERROR && (pressed&BTN_START)){JnbUzeNet_Init();return;}
    if(!jnb_un_active)return;
    net_load();sample(p8);service();
    if(net.rx==2u){leave_loaded();return;}
    /* service() may have just selected the next transaction. Queue its bytes
     * now, rather than waiting for another complete compositor/render pass. */
    if(jnb_un_stage!=JNB_NET_ERROR)poll_tx(JnbNetTime());
    sample(p8);
    net_save();
    u8 busy=net.serial.length || net.serial.pending;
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
    (void)out;
#if JNB_EARLY_INPUT
#if JNB_CONTROLLERS_8BIT
    u8 compact=(u8)((pad>>6)|((pad&BTN_B)?4u:0u));
#else
    u8 compact=(u8)((!!(pad&BTN_LEFT))|((!!(pad&BTN_RIGHT))<<1)|((!!(pad&BTN_B))<<2));
#endif
    if(send_input_now(compact))capture_pending&=(u8)~1u;
#else
    (void)pad;
#endif
    jnb_net_tx_frames++;
    u8 result=changed;changed=0;return result;
}

/* Preserve the live compositor before borrowing its tile scratch. This lets
 * the idle-window pump drain UART without rebuilding sprites on every poll.
 * SPI ownership is guarded, and the caller reserves at least 16 blank lines. */
void JnbUzeNet_Pump(u16 pad){
#if JNB_MODE18 && !defined(JNB_NET_TEST)
    if(!jnb_un_active){
#if JNB_AUDIO
        if(jnb_music_available)JnbAudioService();
#endif
        return;
    }
    if(jnb_un_stage!=JNB_NET_PLAY)return;
    if(!(capture_pending&5u) && !UartUnreadCount())return;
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
