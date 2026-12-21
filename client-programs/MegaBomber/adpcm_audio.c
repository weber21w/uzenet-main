#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <string.h>
#include <uzebox.h>
#include "bootfs.h"
#include "bundle.h"
#include "data/adpcm_music.inc"
#include "adpcm_sfx_ids.h"
#include "adpcm_voice_ids.h"
#include "adpcm_song_ids.h"
#include "adpcm_cache_ids.h"
#include "kernel/spiram.h"
#include "scanlineMixer/spiRamAdpcmMixer.h"
#include "debug_eeprom.h"

/* Retained in every EX map so release verification cannot confuse editions. */
const char mb_ex_adpcm_signature[] PROGMEM __attribute__((used))="MBEXADPC";

#define AUDIO_CENTER 0x80u
#define ADPCM_MENU_SPI_BASE ((u32)MB_BUNDLE_ADPCM_SPI_BANK<<16)
#define ADPCM_GAME_SPI_BASE (ADPCM_MENU_SPI_BASE+(u32)MB_ADPCM_MENU_BYTES)
#define ADPCM_SET_NONE 0u
#define ADPCM_SET_MENU 1u
#define ADPCM_SET_GAME 2u
#define ADPCM_THEME_BOMB 0u
#define ADPCM_THEME_EXTREME 1u
#define AUX_TAG_VOICE 0x80u
#define NO_SEGMENT 0xffu
/* Fade non-looping result/setup cues to true mixer silence before their final
   ADPCM pair.  A 256-pair window is about 135 ms at 15.18 kHz and, unlike a
   source-only fade, suppresses the unavoidable +/-1 predictor dither produced
   while encoding digital silence with the 2-bit precedent codec. */
#define ONESHOT_FADE_PAIRS 256U
typedef char MbAdpcmCacheMustFit[((ADPCM_GAME_SPI_BASE+(u32)MB_ADPCM_GAME_BYTES)<=0x200000UL)?1:-1];

typedef char MbSfxCountMustMatch[(MB_SFX_COUNT==MB_ADPCM_SFX_COUNT)?1:-1];
typedef char MbVoiceCountMustMatch[(MB_VOICE_COUNT==MB_ADPCM_VOICE_COUNT)?1:-1];

typedef struct{
    u32 offset;
    u16 pairs;
    u8 first0;
    u8 first1;
} SegmentDef;

typedef struct{
    const SegmentDef *segments;
    u8 count;
    u8 loop_from;
} TrackDef;

static const SegmentDef seg_title[] PROGMEM=MB_ADPCM_TITLE_SEGMENT_INIT;
static const SegmentDef seg_setup[] PROGMEM=MB_ADPCM_SETUP_SEGMENT_INIT;
static const SegmentDef seg_pregame[] PROGMEM=MB_ADPCM_PREGAME_SEGMENT_INIT;
static const SegmentDef seg_trophy[] PROGMEM=MB_ADPCM_TROPHY_SEGMENT_INIT;
static const SegmentDef seg_draw[] PROGMEM=MB_ADPCM_DRAW_SEGMENT_INIT;
static const SegmentDef seg_bomb[] PROGMEM=MB_ADPCM_BOMB_SEGMENT_INIT;
static const SegmentDef seg_bomb_critical[] PROGMEM=MB_ADPCM_BOMB_CRITICAL_SEGMENT_INIT;
static const SegmentDef seg_extreme[] PROGMEM=MB_ADPCM_EXTREME_SEGMENT_INIT;
static const SegmentDef seg_extreme_critical[] PROGMEM=MB_ADPCM_EXTREME_CRITICAL_SEGMENT_INIT;

#define TRACKDEF(name,prefix) {seg_##name,MB_ADPCM_##prefix##_SEG_COUNT,MB_ADPCM_##prefix##_LOOP_FROM}
static const TrackDef track_title=TRACKDEF(title,TITLE);
static const TrackDef track_setup=TRACKDEF(setup,SETUP);
static const TrackDef track_pregame=TRACKDEF(pregame,PREGAME);
static const TrackDef track_trophy=TRACKDEF(trophy,TROPHY);
static const TrackDef track_draw=TRACKDEF(draw,DRAW);
static const TrackDef track_bomb=TRACKDEF(bomb,BOMB);
static const TrackDef track_bomb_critical=TRACKDEF(bomb_critical,BOMB_CRITICAL);
static const TrackDef track_extreme=TRACKDEF(extreme,EXTREME);
static const TrackDef track_extreme_critical=TRACKDEF(extreme_critical,EXTREME_CRITICAL);

/* State consumed directly by soundMixerSpiRamAdpcm.s. Persistent compressed
 * elasticity is exactly four bytes: two music FIFO bytes + two auxiliary FIFO
 * bytes. There is deliberately no decoded PCM frame buffer. */
volatile u8 spiram_adpcm_music_fifo[2];
volatile u8 spiram_adpcm_music_fifo_valid;
volatile u8 spiram_adpcm_music_pair_terminal;
volatile u8 spiram_adpcm_music_current_end;
volatile u8 spiram_adpcm_music_loop_reset_pending;
volatile u8 spiram_adpcm_music_active;
volatile u8 spiram_adpcm_music_loop;
volatile u8 spiram_adpcm_music_volume;
volatile u8 spiram_adpcm_music_accumulator;
volatile u8 spiram_adpcm_music_adpcm_state;
volatile u8 spiram_adpcm_music_refill_pos[3];
volatile u16 spiram_adpcm_music_refill_pairs;
volatile u8 spiram_adpcm_music_stream_start[3];
volatile u16 spiram_adpcm_music_total_pairs;
volatile u8 spiram_adpcm_music_boundary_pending;

volatile u8 spiram_adpcm_sfx_fifo[2];
volatile u8 spiram_adpcm_sfx_fifo_valid;
volatile u8 spiram_adpcm_sfx_pair_terminal;
volatile u8 spiram_adpcm_sfx_current_end;
volatile u8 spiram_adpcm_sfx_active;
volatile u8 spiram_adpcm_sfx_pending;
volatile u8 spiram_adpcm_sfx_volume;
volatile u8 spiram_adpcm_sfx_pending_volume;
volatile u8 spiram_adpcm_sfx_accumulator;
volatile u8 spiram_adpcm_sfx_adpcm_state;
volatile u8 spiram_adpcm_sfx_refill_pos[3];
volatile u16 spiram_adpcm_sfx_refill_pairs;

volatile u8 spiram_adpcm_spi_enabled;
volatile u8 spiram_adpcm_spi_transaction_open;
volatile u8 spiram_adpcm_spi_fetch_valid;
extern volatile u8 sound_enabled;

/* Legacy sound-engine ABI used by shared MegaBomber code. */
unsigned char masterVolume=255u;
bool playSong=false;
static u8 current_song=MB_ADPCM_NO_SONG;
static u8 paused;
static u8 loaded_set;
static u8 cached_sets;
static u32 adpcm_spi_base=ADPCM_MENU_SPI_BASE;
static u8 game_theme;
static u8 game_critical;
static u8 gAudioReady;
static u8 gSuspendDepth;
#if defined(MB_DEBUG_EEPROM) && defined(MB_DEBUG_LIVE_AUDIO)
static u8 mb_debug_audio_frames;
static u8 mb_debug_audio_done;
#endif

/* Current segmented music program. The assembly raises boundary_pending at
 * the exact sample where the pre-armed next segment becomes current. */
static TrackDef gMusicTrack;
static u8 gMusicNextSeg=NO_SEGMENT;

/* Auxiliary SFX/voice arbitration. */
static u8 aux_priority;
static u8 aux_tag=0xffu;
static u8 aux_protect_left;
static u8 aux_requested_volume;
static u8 explode_cycle;

typedef struct{u32 offset;u16 pairs;u8 protect_frames,priority,first0,first1;} ClipDef;
#define PROTECT_MS(ms) ((u8)(((60U*(ms))+999U)/1000U))
#define SFXDEF(name,ms,pri) {MB_ADPCM_SFX_##name##_OFFSET,(u16)(MB_ADPCM_SFX_##name##_LENGTH/2U),PROTECT_MS(ms),pri,MB_ADPCM_SFX_##name##_FIRST0,MB_ADPCM_SFX_##name##_FIRST1}
#define VOICEDEF(name,ms,pri) {MB_ADPCM_VOICE_##name##_OFFSET,(u16)(MB_ADPCM_VOICE_##name##_LENGTH/2U),PROTECT_MS(ms),pri,MB_ADPCM_VOICE_##name##_FIRST0,MB_ADPCM_VOICE_##name##_FIRST1}
static const ClipDef sfx_defs[MB_SFX_COUNT] PROGMEM={
    SFXDEF(BELL,500,10), SFXDEF(PICKUP,220,4),
    SFXDEF(EXPLODE1,650,9), SFXDEF(EXPLODE2,650,9), SFXDEF(EXPLODE3,650,9),
    SFXDEF(BOUNCE,140,5), SFXDEF(KICK,250,5), SFXDEF(PLANT,70,3),
    SFXDEF(PAUSE,300,10), SFXDEF(SELECT,160,4), SFXDEF(BACK,160,4),
    SFXDEF(CURSOR,40,1), SFXDEF(TELEPORT,350,6),
    SFXDEF(CARTMOVE,80,2),
    SFXDEF(CARTSTOP,100,5), SFXDEF(JUMP,180,6),
};
static const ClipDef voice_defs[MB_VOICE_COUNT] PROGMEM={
    VOICEDEF(STUCK,650,6), VOICEDEF(HURRYUP,700,10), VOICEDEF(DRAWGAME,900,10),
    VOICEDEF(DEATH,420,15), VOICEDEF(THROW,180,4),
};

/* Real kernel symbol. adpcm_audio.h is deliberately not included here so its
 * public WaitVsync macro cannot recurse. */
extern void WaitVsync(int count);

static void put24(volatile u8 out[3],u32 v){out[0]=(u8)v;out[1]=(u8)(v>>8);out[2]=(u8)(v>>16);}
static void get_segment(const TrackDef *t,u8 i,SegmentDef *s){memcpy_P(s,t->segments+i,sizeof(*s));}
static u16 segment_pairs(const SegmentDef *s){return s->pairs;}
static u8 effective_aux_volume(void){
    /* Exact rounded divide-by-255 without pulling a 16-bit divide helper. */
    u16 x=(u16)aux_requested_volume*(u16)masterVolume+127u;
    return (u8)((x+1u+(x>>8))>>8);
}
static void clear_aux_arb(void){aux_priority=0;aux_tag=0xffu;aux_protect_left=0;aux_requested_volume=0;}

static void clear_mixer_state(void){
    spiram_adpcm_music_fifo[0]=spiram_adpcm_music_fifo[1]=0;
    spiram_adpcm_music_fifo_valid=0; spiram_adpcm_music_pair_terminal=0;
    spiram_adpcm_music_current_end=0; spiram_adpcm_music_loop_reset_pending=0;
    spiram_adpcm_music_active=0; spiram_adpcm_music_loop=0; spiram_adpcm_music_volume=0;
    spiram_adpcm_music_accumulator=AUDIO_CENTER; spiram_adpcm_music_adpcm_state=0;
    put24(spiram_adpcm_music_refill_pos,0); spiram_adpcm_music_refill_pairs=0;
    put24(spiram_adpcm_music_stream_start,0); spiram_adpcm_music_total_pairs=0;
    spiram_adpcm_music_boundary_pending=0;
    spiram_adpcm_sfx_fifo[0]=spiram_adpcm_sfx_fifo[1]=0;
    spiram_adpcm_sfx_fifo_valid=0; spiram_adpcm_sfx_pair_terminal=0;
    spiram_adpcm_sfx_current_end=0; spiram_adpcm_sfx_active=0; spiram_adpcm_sfx_pending=0;
    spiram_adpcm_sfx_volume=0; spiram_adpcm_sfx_pending_volume=0;
    spiram_adpcm_sfx_accumulator=AUDIO_CENTER; spiram_adpcm_sfx_adpcm_state=0;
    put24(spiram_adpcm_sfx_refill_pos,0); spiram_adpcm_sfx_refill_pairs=0;
    spiram_adpcm_spi_transaction_open=0; spiram_adpcm_spi_fetch_valid=0;
    GPIOR0=0; GPIOR1=0;
}

typedef struct{u8 sreg,epoch;} MixerGuard;
static MixerGuard lock_mixer_quiescent(void){
    MixerGuard g;
#ifdef __AVR__
    if(gAudioReady && spiram_adpcm_spi_enabled){
        for(;;){
            u8 epoch=SpiRamAdpcmWaitQuiescentBoundary();
            u8 s=SREG,status;
            cli(); status=GPIOR2;
            if((status&SPIRAM_ADPCM_EPOCH_MASK)==epoch){g.sreg=s;g.epoch=epoch;break;}
            SREG=s;
        }
    }else{g.sreg=SREG;cli();g.epoch=(u8)(GPIOR2&SPIRAM_ADPCM_EPOCH_MASK);}
#else
    g.sreg=SREG;cli();g.epoch=(u8)(GPIOR2&SPIRAM_ADPCM_EPOCH_MASK);
#endif
    return g;
}
static void finish_mixer_update(MixerGuard g,u8 epoch,u8 enable){
    spiram_adpcm_spi_transaction_open=0;spiram_adpcm_spi_fetch_valid=0;
#ifdef __AVR__
    PORTA|=_BV(PA4);
#endif
    GPIOR2=(u8)(epoch&SPIRAM_ADPCM_EPOCH_MASK);spiram_adpcm_spi_enabled=enable;SREG=g.sreg;
}

typedef struct{
    u8 mf[2],mfv,mpt,mce,mlrp,ma,ml,mv,macc,mstate,mpos[3];u16 mpairs;u8 mstart[3];u16 mtot;u8 mbound;
    u8 sf[2],sfv,spt,sce,sa,sp,sv,spv,sacc,sstate,spos[3];u16 spairs;
    u8 pm,ps,epoch,spi;
} AudioSnapshot;
static AudioSnapshot snap;
static void snapshot_state(void){
    snap.mf[0]=spiram_adpcm_music_fifo[0];snap.mf[1]=spiram_adpcm_music_fifo[1];snap.mfv=spiram_adpcm_music_fifo_valid;
    snap.mpt=spiram_adpcm_music_pair_terminal;snap.mce=spiram_adpcm_music_current_end;snap.mlrp=spiram_adpcm_music_loop_reset_pending;
    snap.ma=spiram_adpcm_music_active;snap.ml=spiram_adpcm_music_loop;snap.mv=spiram_adpcm_music_volume;snap.macc=spiram_adpcm_music_accumulator;snap.mstate=spiram_adpcm_music_adpcm_state;
    snap.mpos[0]=spiram_adpcm_music_refill_pos[0];snap.mpos[1]=spiram_adpcm_music_refill_pos[1];snap.mpos[2]=spiram_adpcm_music_refill_pos[2];snap.mpairs=spiram_adpcm_music_refill_pairs;
    snap.mstart[0]=spiram_adpcm_music_stream_start[0];snap.mstart[1]=spiram_adpcm_music_stream_start[1];snap.mstart[2]=spiram_adpcm_music_stream_start[2];snap.mtot=spiram_adpcm_music_total_pairs;snap.mbound=spiram_adpcm_music_boundary_pending;
    snap.sf[0]=spiram_adpcm_sfx_fifo[0];snap.sf[1]=spiram_adpcm_sfx_fifo[1];snap.sfv=spiram_adpcm_sfx_fifo_valid;snap.spt=spiram_adpcm_sfx_pair_terminal;snap.sce=spiram_adpcm_sfx_current_end;
    snap.sa=spiram_adpcm_sfx_active;snap.sp=spiram_adpcm_sfx_pending;snap.sv=spiram_adpcm_sfx_volume;snap.spv=spiram_adpcm_sfx_pending_volume;snap.sacc=spiram_adpcm_sfx_accumulator;snap.sstate=spiram_adpcm_sfx_adpcm_state;
    snap.spos[0]=spiram_adpcm_sfx_refill_pos[0];snap.spos[1]=spiram_adpcm_sfx_refill_pos[1];snap.spos[2]=spiram_adpcm_sfx_refill_pos[2];snap.spairs=spiram_adpcm_sfx_refill_pairs;
    snap.pm=GPIOR0;snap.ps=GPIOR1;snap.epoch=(u8)(GPIOR2&SPIRAM_ADPCM_EPOCH_MASK);snap.spi=spiram_adpcm_spi_enabled;
}
static void restore_state(void){
    spiram_adpcm_music_fifo[0]=snap.mf[0];spiram_adpcm_music_fifo[1]=snap.mf[1];spiram_adpcm_music_fifo_valid=snap.mfv;spiram_adpcm_music_pair_terminal=snap.mpt;spiram_adpcm_music_current_end=snap.mce;spiram_adpcm_music_loop_reset_pending=snap.mlrp;
    spiram_adpcm_music_active=snap.ma;spiram_adpcm_music_loop=snap.ml;spiram_adpcm_music_volume=snap.mv;spiram_adpcm_music_accumulator=snap.macc;spiram_adpcm_music_adpcm_state=snap.mstate;
    spiram_adpcm_music_refill_pos[0]=snap.mpos[0];spiram_adpcm_music_refill_pos[1]=snap.mpos[1];spiram_adpcm_music_refill_pos[2]=snap.mpos[2];spiram_adpcm_music_refill_pairs=snap.mpairs;
    spiram_adpcm_music_stream_start[0]=snap.mstart[0];spiram_adpcm_music_stream_start[1]=snap.mstart[1];spiram_adpcm_music_stream_start[2]=snap.mstart[2];spiram_adpcm_music_total_pairs=snap.mtot;spiram_adpcm_music_boundary_pending=snap.mbound;
    spiram_adpcm_sfx_fifo[0]=snap.sf[0];spiram_adpcm_sfx_fifo[1]=snap.sf[1];spiram_adpcm_sfx_fifo_valid=snap.sfv;spiram_adpcm_sfx_pair_terminal=snap.spt;spiram_adpcm_sfx_current_end=snap.sce;
    spiram_adpcm_sfx_active=snap.sa;spiram_adpcm_sfx_pending=snap.sp;spiram_adpcm_sfx_volume=snap.sv;spiram_adpcm_sfx_pending_volume=snap.spv;spiram_adpcm_sfx_accumulator=snap.sacc;spiram_adpcm_sfx_adpcm_state=snap.sstate;
    spiram_adpcm_sfx_refill_pos[0]=snap.spos[0];spiram_adpcm_sfx_refill_pos[1]=snap.spos[1];spiram_adpcm_sfx_refill_pos[2]=snap.spos[2];spiram_adpcm_sfx_refill_pairs=snap.spairs;
    GPIOR0=snap.pm;GPIOR1=snap.ps;GPIOR2=snap.epoch;spiram_adpcm_spi_transaction_open=0;spiram_adpcm_spi_fetch_valid=0;spiram_adpcm_spi_enabled=snap.spi;
}
static void restore_spiram_bus(void){
    SpiRamSeqReadStart((u8)(adpcm_spi_base>>16),(u16)adpcm_spi_base);(void)SpiRamSeqReadU8();SpiRamSeqReadEnd();
}

/* Foreground SPI users run between scanline mixer sessions.  Reapply the
   normal kernel SPI-RAM bus setup after the mixer has been gated so ordinary
   SpiRamRead/SpiRamWrite routines see the same peripheral state as after
   SpiRamInit(), without performing its destructive RAM-size probe. */
static void prepare_foreground_spiram(void){
#ifdef __AVR__
    { volatile u8 spi_status=SPSR; volatile u8 spi_data=SPDR;
      (void)spi_status; (void)spi_data; }
    SPCR=(1<<SPE)|(1<<MSTR);
    SPSR=(1<<SPI2X);
    DDRB|=(1<<PB7)|(1<<PB5);
    PORTA|=_BV(PA4);
    DDRA|=_BV(PA4);
#endif
}
void MbAdpcmSuspendForSpi(void){
    MixerGuard g;
    if(!gAudioReady){++gSuspendDepth;return;} if(gSuspendDepth++)return;
    g=lock_mixer_quiescent();snapshot_state();spiram_adpcm_spi_enabled=0;clear_mixer_state();
    prepare_foreground_spiram();
    SREG=g.sreg;
}
void MbAdpcmResumeAfterSpi(void){
    u8 s;
    if(!gSuspendDepth)return;if(--gSuspendDepth)return;if(!gAudioReady)return;
    restore_spiram_bus();s=SREG;cli();restore_state();
#ifdef __AVR__
    PORTA|=_BV(PA4);
#endif
    SREG=s;
}

static u8 next_segment_index(u8 cur){
    if(cur+1u<gMusicTrack.count)return (u8)(cur+1u);
    return gMusicTrack.loop_from;
}
static void arm_following_segment_locked(u8 cur){
    SegmentDef n;u8 ni=next_segment_index(cur);
    gMusicNextSeg=ni;
    if(ni==NO_SEGMENT){spiram_adpcm_music_loop=0;put24(spiram_adpcm_music_stream_start,0);spiram_adpcm_music_total_pairs=0;return;}
    get_segment(&gMusicTrack,ni,&n);spiram_adpcm_music_loop=1;
    put24(spiram_adpcm_music_stream_start,adpcm_spi_base+n.offset);spiram_adpcm_music_total_pairs=segment_pairs(&n);
}
static u8 start_track(const TrackDef *t){
    SegmentDef s;u16 pairs;MixerGuard g;
    if(!gAudioReady||!t||!t->count)return 0;get_segment(t,0,&s);pairs=segment_pairs(&s);if(!pairs)return 0;
    g=lock_mixer_quiescent();spiram_adpcm_spi_enabled=0;
    /* Begin from Tower's predictor-neutral four-symbol lead. Packed 0x66
       decodes +1,-1,+1,-1 from reset, returning both ADPCM state and
       accumulator to their exact reset values before FIFO slot 0 becomes the
       current byte. A zero lead permanently biases the predictor. */
    clear_mixer_state();gMusicTrack=*t;
#if defined(MB_DEBUG_EEPROM) && defined(MB_DEBUG_LIVE_AUDIO)
    mb_debug_audio_frames=0u;
    mb_debug_audio_done=0u;
#endif
    spiram_adpcm_music_fifo[0]=s.first0;spiram_adpcm_music_fifo[1]=s.first1;spiram_adpcm_music_fifo_valid=3;
    spiram_adpcm_music_pair_terminal=(pairs==1u);spiram_adpcm_music_accumulator=AUDIO_CENTER;spiram_adpcm_music_adpcm_state=0;
    put24(spiram_adpcm_music_refill_pos,adpcm_spi_base+s.offset+2u);spiram_adpcm_music_refill_pairs=(u16)(pairs-1u);
    spiram_adpcm_music_active=1;spiram_adpcm_music_volume=masterVolume;spiram_adpcm_music_boundary_pending=0;
    arm_following_segment_locked(0);clear_aux_arb();
    GPIOR0=0x66u;
    finish_mixer_update(g,0u,1u);return 1;
}

static u8 load_set(u8 set){
    u8 ok=1,bit;u32 base,source,bytes;MixerGuard g;u8 have=gAudioReady;
    if(set==ADPCM_SET_MENU){bit=MB_ADPCM_CACHE_MENU;base=ADPCM_MENU_SPI_BASE;source=MB_ADPCM_MENU_SOURCE_OFFSET;bytes=MB_ADPCM_MENU_BYTES;}
    else if(set==ADPCM_SET_GAME){bit=MB_ADPCM_CACHE_GAME;base=ADPCM_GAME_SPI_BASE;source=MB_ADPCM_GAME_SOURCE_OFFSET;bytes=MB_ADPCM_GAME_BYTES;}
    else return 0;
#if MAP == 0
    /* MAP0 owns cache diagnostics. Child maps trust the checksummed handoff so
       they do not carry this verifier in each 60K executable. */
    if(cached_sets&bit){
        if(!BootFsVerifyAdpcmSet(source,bytes,base))
            cached_sets=(u8)(cached_sets&~bit);
    }
#endif
    if(loaded_set==set && (cached_sets&bit))return 1;
    if(have){g=lock_mixer_quiescent();spiram_adpcm_spi_enabled=0;clear_mixer_state();SREG=g.sreg;}
    else{spiram_adpcm_spi_enabled=0;clear_mixer_state();}
    playSong=false;paused=0;current_song=MB_ADPCM_NO_SONG;clear_aux_arb();
    adpcm_spi_base=base;
    if(!(cached_sets&bit)){
#if MAP == 0
        ok=BootFsLoadAdpcmSet(source,bytes,base);
        if(ok)cached_sets|=bit;
#else
        /* Child ROMs never carry SD/FAT audio reload code. */
        ok=0;
#endif
    }
    if(ok)loaded_set=set;else loaded_set=ADPCM_SET_NONE;
    restore_spiram_bus();
    {u8 sr=SREG;cli();clear_mixer_state();GPIOR2=0;spiram_adpcm_spi_enabled=ok?1u:0u;sound_enabled=1;SREG=sr;}
    gAudioReady=ok?1u:0u;return ok;
}

void MbAdpcmInit(u8 cache_mask,u8 resume_to_game){
    if(pgm_read_byte(mb_ex_adpcm_signature)!='M')return;
    loaded_set=ADPCM_SET_NONE;cached_sets=(u8)(cache_mask&(MB_ADPCM_CACHE_MENU|MB_ADPCM_CACHE_GAME));
    adpcm_spi_base=ADPCM_MENU_SPI_BASE;gAudioReady=0;gSuspendDepth=0;playSong=false;paused=0;current_song=MB_ADPCM_NO_SONG;
#if MAP == 0
    /* MAP0 proves the 2 MiB capacity before it ever fills the persistent image. */
    if(!BootFsAdpcmCapacityReady()){
        cached_sets=0;
        spiram_adpcm_spi_enabled=0;
        return;
    }
#else
    /* Child maps trust only a validated handoff containing both resident sets. */
    if((cached_sets&(MB_ADPCM_CACHE_MENU|MB_ADPCM_CACHE_GAME)) !=
       (MB_ADPCM_CACHE_MENU|MB_ADPCM_CACHE_GAME)){
        cached_sets=0;
        spiram_adpcm_spi_enabled=0;
        return;
    }
#endif
    game_theme=ADPCM_THEME_BOMB;game_critical=0;explode_cycle=0;clear_aux_arb();spiram_adpcm_spi_enabled=0;clear_mixer_state();GPIOR2=0;sound_enabled=1;
    /* 2 MiB holds common assets plus both fixed ADPCM sets simultaneously.
       MAP0 fills both sets once. A chainloaded child requires both validated
       resident sets; only MAP0 contains code capable of repairing either one. */
    if(resume_to_game){
        if(!load_set(ADPCM_SET_GAME)) loaded_set=ADPCM_SET_NONE;
    }else if(load_set(ADPCM_SET_MENU) && load_set(ADPCM_SET_GAME)){
        (void)load_set(ADPCM_SET_MENU);
    }else{
        loaded_set=ADPCM_SET_NONE;
    }
}
u8 MbAdpcmReady(void){return gAudioReady&&loaded_set!=ADPCM_SET_NONE;}
u8 MbAdpcmSfxBusy(void){return (spiram_adpcm_sfx_active||spiram_adpcm_sfx_pending)?1u:0u;}
u8 MbAdpcmCacheMask(void){return cached_sets;}

#if defined(MB_DEBUG_EEPROM) && defined(MB_DEBUG_LIVE_AUDIO)
/* Capture one live music refill after the title has been running long enough
   to leave its startup pair.  At a quiescent boundary, refill_pos-2 is the
   most recently fetched music pair.  Comparing it with the FIFO tells us
   whether the scanline SPI transaction itself is returning the right bytes. */
static void MbAdpcmDebugCaptureLiveFetch(void){
    u32 pos,probe;
    u8 mem[8];
    MbAdpcmSuspendForSpi();
    pos=(u32)snap.mpos[0]|((u32)snap.mpos[1]<<8)|((u32)snap.mpos[2]<<16);
    probe=(pos>=2u)?pos-2u:pos;
    MbDbgWrite(0x80,0xD2);
    MbDbgWrite(0x81,snap.epoch);
    MbDbgWrite(0x82,snap.pm);
    MbDbgWrite(0x83,snap.mf[0]);
    MbDbgWrite(0x84,snap.mf[1]);
    MbDbgWrite(0x85,snap.mfv);
    MbDbgWrite(0x86,snap.mstate);
    MbDbgWrite(0x87,snap.macc);
    MbDbgWrite(0x88,(u8)pos);
    MbDbgWrite(0x89,(u8)(pos>>8));
    MbDbgWrite(0x8A,(u8)(pos>>16));
    MbDbgWrite(0x8B,(u8)snap.mpairs);
    MbDbgWrite(0x8C,(u8)(snap.mpairs>>8));
    MbDbgWrite(0x8D,snap.spi);
    MbDbgWrite(0x8E,spiram_adpcm_spi_transaction_open);
    MbDbgWrite(0x8F,spiram_adpcm_spi_fetch_valid);
    prepare_foreground_spiram();
    SpiRamReadInto((u8)(probe>>16),(u16)probe,mem,sizeof(mem));
    for(u8 i=0;i<8;i++)MbDbgWrite((u8)(0x90+i),mem[i]);
    MbDbgWrite(0x98,(mem[0]==snap.mf[0]&&mem[1]==snap.mf[1])?0xC1:0xC0);
    MbDbgWrite(0x99,SPCR);
    MbDbgWrite(0x9A,SPSR);
    MbDbgWrite(0x9B,PORTA);
    MbDbgWrite(0x9C,DDRA);
    MbDbgWrite(0x9D,DDRB);
    MbAdpcmResumeAfterSpi();
}
#endif

/* Called by the kernel's custom MixSound slot exactly once per VSync. This is
 * deliberately nonblocking: during VBlank there is no normal-HSync decoder
 * running, so segmented-track housekeeping can be updated directly without
 * waiting for a scanline epoch. This keeps music state advancing through
 * blocking FadeOut/FadeIn calls and other foreground waits. */
static u8 song_needs_terminal_fade(void){
    return current_song==TITLE_SONG_OFFSET || current_song==PREGAME_SONG_OFFSET ||
           current_song==TROPHY_SONG_OFFSET || current_song==DRAW_SONG_OFFSET;
}

void MbAdpcmVsyncService(void){
    if(!gAudioReady || gSuspendDepth)return;
#if defined(MB_DEBUG_EEPROM) && defined(MB_DEBUG_LIVE_AUDIO)
    if(playSong&&!mb_debug_audio_done){
        if(++mb_debug_audio_frames==8u){
            mb_debug_audio_done=1u;
            /* The live-fetch diagnostic takes foreground SPI ownership and is
             * not safe from inside the kernel callback. Defer it to the next
             * normal MbAdpcmService() opportunity. */
        }
    }
#endif
    if(paused||!playSong){
        spiram_adpcm_music_volume=0u;
    }else if(song_needs_terminal_fade() && gMusicNextSeg==NO_SEGMENT &&
             spiram_adpcm_music_refill_pairs<ONESHOT_FADE_PAIRS){
        /* Refill-pair count intentionally reaches zero while the final FIFO
           bytes are still playing, so the very end is guaranteed to be true
           mixer silence instead of low-level ADPCM predictor chatter. */
        spiram_adpcm_music_volume=(u8)(((u16)masterVolume*
            spiram_adpcm_music_refill_pairs)>>8);
    }else{
        spiram_adpcm_music_volume=masterVolume;
    }
    if(spiram_adpcm_sfx_active||spiram_adpcm_sfx_pending){
        u8 ev=effective_aux_volume();spiram_adpcm_sfx_volume=ev;spiram_adpcm_sfx_pending_volume=ev;
        if(aux_protect_left)aux_protect_left--;
    }else clear_aux_arb();

    if(spiram_adpcm_music_boundary_pending){
        spiram_adpcm_music_boundary_pending=0;
        if(gMusicNextSeg!=NO_SEGMENT)arm_following_segment_locked(gMusicNextSeg);
    }
    if(playSong&&!spiram_adpcm_music_active)playSong=false;
}

/* Retained for callers/debug builds. Normal frame housekeeping now comes from
 * the kernel even while the application is inside a blocking helper. */
void MbAdpcmService(void){
#if defined(MB_DEBUG_EEPROM) && defined(MB_DEBUG_LIVE_AUDIO)
    if(gAudioReady && !gSuspendDepth && playSong && mb_debug_audio_done==1u){
        mb_debug_audio_done=2u;
        MbAdpcmDebugCaptureLiveFetch();
    }
#endif
}
void MbAdpcmWaitVsync(int count){while(count--){WaitVsync(1);MbAdpcmService();}}

void MbAdpcmPrepareMenu(void){(void)load_set(ADPCM_SET_MENU);game_critical=0;}
void MbAdpcmPrepareMatch(u8 theme){
#ifdef MB_DEBUG_EEPROM
    MbDbgWrite(0xA0,0xE8);
#endif
    {u8 ok=load_set(ADPCM_SET_GAME);
#ifdef MB_DEBUG_EEPROM
     MbDbgWrite(0xA1,ok?0xE9:0xE0); MbDbgWrite(0xA2,loaded_set); MbDbgWrite(0xA3,gAudioReady);
#endif
    }
    game_theme=(theme&1u)?ADPCM_THEME_EXTREME:ADPCM_THEME_BOMB;game_critical=0;
}
u8 MbAdpcmTheme(void){return game_theme;}
void InitMusicPlayer(const struct PatchStruct *p){(void)p;}
void SetMasterVolume(unsigned char v){masterVolume=v;}

void StartSong(u16 song){
    const TrackDef *t=0;
    u8 id=(u8)song;
    current_song=id;paused=0;playSong=true;
    if(loaded_set==ADPCM_SET_GAME){
        if(id==STAGE_SONG_OFFSET){
            if(game_theme==ADPCM_THEME_EXTREME)t=game_critical?&track_extreme_critical:&track_extreme;
            else t=game_critical?&track_bomb_critical:&track_bomb;
        }
    }else{
        if(id==TITLE_SONG_OFFSET)t=&track_title;
        else if(id==SETUP_SONG_OFFSET)t=&track_setup;
        else if(id==PREGAME_SONG_OFFSET)t=&track_pregame;
        else if(id==TROPHY_SONG_OFFSET)t=&track_trophy;
        else if(id==DRAW_SONG_OFFSET)t=&track_draw;
    }
    if(!t||!start_track(t))playSong=false;
}
void StopSong(void){paused=1;playSong=false;spiram_adpcm_music_volume=0;}
void ResumeSong(void){if(spiram_adpcm_music_active){paused=0;playSong=true;spiram_adpcm_music_volume=masterVolume;}}
void RestartSong(void){if(current_song!=MB_ADPCM_NO_SONG)StartSong(current_song);}
void MbAdpcmEnterCritical(void){if(loaded_set!=ADPCM_SET_GAME||game_critical)return;game_critical=1;if(current_song==STAGE_SONG_OFFSET)StartSong(STAGE_SONG_OFFSET);}

static u8 clip_may_start(u8 tag,u8 pri,bool retrig){
    if(!(spiram_adpcm_sfx_active||spiram_adpcm_sfx_pending))return 1;
    if(pri<aux_priority&&aux_protect_left)return 0;
    if(pri==aux_priority&&aux_protect_left&&!retrig)return 0;
    if(tag==aux_tag&&!retrig&&aux_protect_left)return 0;
    return 1;
}
static void trigger_aux(u8 tag,const ClipDef *d,u8 volume,bool retrig){
    u16 pairs;MixerGuard g;u8 ev;
    if(!gAudioReady||!d->pairs)return;pairs=d->pairs;
    g=lock_mixer_quiescent();spiram_adpcm_spi_enabled=0;
    if(!clip_may_start(tag,d->priority,retrig)){finish_mixer_update(g,g.epoch,1u);return;}
    spiram_adpcm_sfx_active=0;spiram_adpcm_sfx_pending=0;spiram_adpcm_sfx_volume=0;
    spiram_adpcm_sfx_fifo[0]=d->first0;spiram_adpcm_sfx_fifo[1]=d->first1;spiram_adpcm_sfx_fifo_valid=3;
    spiram_adpcm_sfx_pair_terminal=(pairs==1u);spiram_adpcm_sfx_current_end=0;spiram_adpcm_sfx_accumulator=AUDIO_CENTER;spiram_adpcm_sfx_adpcm_state=0;
    put24(spiram_adpcm_sfx_refill_pos,adpcm_spi_base+d->offset+2u);spiram_adpcm_sfx_refill_pairs=(u16)(pairs-1u);
    aux_requested_volume=volume;ev=effective_aux_volume();spiram_adpcm_sfx_pending_volume=ev;spiram_adpcm_sfx_pending=1;
    aux_priority=d->priority;aux_tag=tag;aux_protect_left=d->protect_frames;
    finish_mixer_update(g,g.epoch,1u);
}
void MbAdpcmTriggerSfx(u8 id,u8 volume,bool retrig){ClipDef d;if(id>=MB_SFX_COUNT)return;memcpy_P(&d,&sfx_defs[id],sizeof(d));trigger_aux(id,&d,volume,retrig);}
void MbAdpcmTriggerVoice(u8 id,u8 volume,bool retrig){ClipDef d;if(id>=MB_VOICE_COUNT)return;memcpy_P(&d,&voice_defs[id],sizeof(d));trigger_aux((u8)(AUX_TAG_VOICE|id),&d,volume,retrig);}

void TriggerFx(unsigned char patch,unsigned char volume,bool retrig){
    u8 id;switch(patch){
    case 0:id=MB_SFX_CURSOR;break;case 3:id=(u8)(MB_SFX_EXPLODE1+(explode_cycle++%3u));retrig=false;break;
    case 5:id=MB_SFX_PICKUP;break;case 6:case 7:id=MB_SFX_BELL;break;case 8:id=MB_SFX_PLANT;break;
    case 9:case 10:id=MB_SFX_BOUNCE;break;case 11:id=MB_SFX_EXPLODE3;retrig=true;break;default:return;}
    MbAdpcmTriggerSfx(id,volume,retrig);
}
