#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <string.h>
#include <uzebox.h>
#include "bootfs.h"
#include "bundle.h"
#include "data/adpcm4_music.inc"
#include "adpcm_sfx_ids.h"
#include "adpcm_voice_ids.h"
#include "adpcm_song_ids.h"
#include "adpcm_cache_ids.h"
#include "kernel/spiram.h"
#include "scanlineMixer/spiRamAdpcmMixer.h"
#include "scanlineMixer/spiRamAdpcmLayout.h"

#define AUDIO_CENTER 0x80u
#define ADPCM4_COMMON_SPI_BASE ((u32)MB_BUNDLE_ADPCM_SPI_BANK<<16)
#define ADPCM4_MENU_SPI_BASE (ADPCM4_COMMON_SPI_BASE+(u32)MB_ADPCM4_COMMON_BYTES)
#define ADPCM4_GAME_SPI_BASE (ADPCM4_MENU_SPI_BASE+(u32)MB_ADPCM4_MENU_BYTES)
#define ADPCM_SET_NONE 0u
#define ADPCM_SET_MENU 1u
#define ADPCM_SET_GAME 2u
#define ADPCM_THEME_BOMB 0u
#define ADPCM_THEME_EXTREME 1u
#define AUX_TAG_VOICE 0x80u
#define NO_SEGMENT 0xffu
/* 4-bit music is counted in four-byte / eight-sample quads. */
#define ONESHOT_FADE_QUADS 256U

typedef char MbAdpcm4CacheMustFit[((ADPCM4_GAME_SPI_BASE+(u32)MB_ADPCM4_GAME_BYTES)<=0x400000UL)?1:-1];
typedef char MbAdpcm4SfxCountMustMatch[(MB_SFX_COUNT==MB_ADPCM4_SFX_COUNT)?1:-1];
typedef char MbAdpcm4VoiceCountMustMatch[(MB_VOICE_COUNT==MB_ADPCM4_VOICE_COUNT)?1:-1];

typedef struct{
    u32 offset;
    u16 quads;
    u8 first0,first1,first2,first3;
} SegmentDef;
typedef struct{const SegmentDef *segments;u8 count,loop_from;} TrackDef;

static const SegmentDef seg_title[] PROGMEM=MB_ADPCM4_TITLE_SEGMENT_INIT;
static const SegmentDef seg_setup[] PROGMEM=MB_ADPCM4_SETUP_SEGMENT_INIT;
static const SegmentDef seg_pregame[] PROGMEM=MB_ADPCM4_PREGAME_SEGMENT_INIT;
static const SegmentDef seg_trophy[] PROGMEM=MB_ADPCM4_TROPHY_SEGMENT_INIT;
static const SegmentDef seg_draw[] PROGMEM=MB_ADPCM4_DRAW_SEGMENT_INIT;
static const SegmentDef seg_winner[] PROGMEM=MB_ADPCM4_WINNER_SEGMENT_INIT;
static const SegmentDef seg_bomb[] PROGMEM=MB_ADPCM4_BOMB_SEGMENT_INIT;
static const SegmentDef seg_bomb_critical[] PROGMEM=MB_ADPCM4_BOMB_CRITICAL_SEGMENT_INIT;
static const SegmentDef seg_extreme[] PROGMEM=MB_ADPCM4_EXTREME_SEGMENT_INIT;
static const SegmentDef seg_extreme_critical[] PROGMEM=MB_ADPCM4_EXTREME_CRITICAL_SEGMENT_INIT;
#define TRACKDEF(name,prefix) {seg_##name,MB_ADPCM4_##prefix##_SEG_COUNT,MB_ADPCM4_##prefix##_LOOP_FROM}
static const TrackDef track_title PROGMEM=TRACKDEF(title,TITLE);
static const TrackDef track_setup PROGMEM=TRACKDEF(setup,SETUP);
static const TrackDef track_pregame PROGMEM=TRACKDEF(pregame,PREGAME);
static const TrackDef track_trophy PROGMEM=TRACKDEF(trophy,TROPHY);
static const TrackDef track_draw PROGMEM=TRACKDEF(draw,DRAW);
static const TrackDef track_winner PROGMEM=TRACKDEF(winner,WINNER);
static const TrackDef track_bomb PROGMEM=TRACKDEF(bomb,BOMB);
static const TrackDef track_bomb_critical PROGMEM=TRACKDEF(bomb_critical,BOMB_CRITICAL);
static const TrackDef track_extreme PROGMEM=TRACKDEF(extreme,EXTREME);
static const TrackDef track_extreme_critical PROGMEM=TRACKDEF(extreme_critical,EXTREME_CRITICAL);

/* Hybrid scanline state. Music FIFO is one 8-sample 4-bit quad; SFX FIFO is
 * one 8-sample 2-bit pair. The current packed bytes live in GPIOR0/GPIOR1.
 *
 * All mixer variables form ONE contiguous block shared with the assembly
 * mixer (layout in scanlineMixer/spiRamAdpcmLayout.h).  The historical
 * spiram_adpcm_* names below are macros onto its fields, so the rest of this
 * file is unchanged, while suspend/resume/clear become memcpy()/memset(). */
typedef struct{
    u8 music_fifo[4];
    u8 music_fifo_valid;
    u8 music_pair_terminal; /* semantic: next quad terminal */
    u8 music_current_end;
    u8 music_active;
    u8 music_loop;
    u8 music_volume;
    u8 music_accumulator;
    u8 music_adpcm_state;
    u8 music_refill_pos[3];
    u16 music_refill_pairs; /* semantic: remaining quads */
    u8 music_stream_start[3];
    u16 music_total_pairs; /* semantic: quads */
    u8 music_boundary_pending;
    u8 music_half_valid;
    u8 music_transition_pending;
    u8 sfx_fifo[2];
    u8 sfx_fifo_valid;
    u8 sfx_pair_terminal;
    u8 sfx_current_end;
    u8 sfx_active;
    u8 sfx_pending;
    u8 sfx_volume;
    u8 sfx_pending_volume;
    u8 sfx_accumulator;
    u8 sfx_adpcm_state;
    u8 sfx_refill_pos[3];
    u16 sfx_refill_pairs;
    u8 spi_enabled;
    u8 spi_transaction_open;
    u8 spi_fetch_valid;
} MbMix;
#ifdef MB_RESIDENT_PROTOTYPE
extern volatile MbMix mb_mix;
#else
volatile MbMix mb_mix;
#endif
#define MBMIX_CHECK(field,OFF) typedef char MbMixLayout_##field[(__builtin_offsetof(MbMix,field)==(OFF))?1:-1]
MBMIX_CHECK(music_fifo,MBMIX_MUSIC_FIFO);
MBMIX_CHECK(music_fifo_valid,MBMIX_MUSIC_FIFO_VALID);
MBMIX_CHECK(music_pair_terminal,MBMIX_MUSIC_PAIR_TERMINAL);
MBMIX_CHECK(music_current_end,MBMIX_MUSIC_CURRENT_END);
MBMIX_CHECK(music_active,MBMIX_MUSIC_ACTIVE);
MBMIX_CHECK(music_loop,MBMIX_MUSIC_LOOP);
MBMIX_CHECK(music_volume,MBMIX_MUSIC_VOLUME);
MBMIX_CHECK(music_accumulator,MBMIX_MUSIC_ACCUMULATOR);
MBMIX_CHECK(music_adpcm_state,MBMIX_MUSIC_ADPCM_STATE);
MBMIX_CHECK(music_refill_pos,MBMIX_MUSIC_REFILL_POS);
MBMIX_CHECK(music_refill_pairs,MBMIX_MUSIC_REFILL_PAIRS);
MBMIX_CHECK(music_stream_start,MBMIX_MUSIC_STREAM_START);
MBMIX_CHECK(music_total_pairs,MBMIX_MUSIC_TOTAL_PAIRS);
MBMIX_CHECK(music_boundary_pending,MBMIX_MUSIC_BOUNDARY_PENDING);
MBMIX_CHECK(music_half_valid,MBMIX_MUSIC_HALF_VALID);
MBMIX_CHECK(music_transition_pending,MBMIX_MUSIC_TRANSITION_PENDING);
MBMIX_CHECK(sfx_fifo,MBMIX_SFX_FIFO);
MBMIX_CHECK(sfx_fifo_valid,MBMIX_SFX_FIFO_VALID);
MBMIX_CHECK(sfx_pair_terminal,MBMIX_SFX_PAIR_TERMINAL);
MBMIX_CHECK(sfx_current_end,MBMIX_SFX_CURRENT_END);
MBMIX_CHECK(sfx_active,MBMIX_SFX_ACTIVE);
MBMIX_CHECK(sfx_pending,MBMIX_SFX_PENDING);
MBMIX_CHECK(sfx_volume,MBMIX_SFX_VOLUME);
MBMIX_CHECK(sfx_pending_volume,MBMIX_SFX_PENDING_VOLUME);
MBMIX_CHECK(sfx_accumulator,MBMIX_SFX_ACCUMULATOR);
MBMIX_CHECK(sfx_adpcm_state,MBMIX_SFX_ADPCM_STATE);
MBMIX_CHECK(sfx_refill_pos,MBMIX_SFX_REFILL_POS);
MBMIX_CHECK(sfx_refill_pairs,MBMIX_SFX_REFILL_PAIRS);
MBMIX_CHECK(spi_enabled,MBMIX_SPI_ENABLED);
MBMIX_CHECK(spi_transaction_open,MBMIX_SPI_TRANSACTION_OPEN);
MBMIX_CHECK(spi_fetch_valid,MBMIX_SPI_FETCH_VALID);
typedef char MbMixLayout_size[(sizeof(MbMix)==MBMIX_SIZE)?1:-1];
#define spiram_adpcm_music_fifo mb_mix.music_fifo
#define spiram_adpcm_music_fifo_valid mb_mix.music_fifo_valid
#define spiram_adpcm_music_pair_terminal mb_mix.music_pair_terminal
#define spiram_adpcm_music_current_end mb_mix.music_current_end
#define spiram_adpcm_music_active mb_mix.music_active
#define spiram_adpcm_music_loop mb_mix.music_loop
#define spiram_adpcm_music_volume mb_mix.music_volume
#define spiram_adpcm_music_accumulator mb_mix.music_accumulator
#define spiram_adpcm_music_adpcm_state mb_mix.music_adpcm_state
#define spiram_adpcm_music_refill_pos mb_mix.music_refill_pos
#define spiram_adpcm_music_refill_pairs mb_mix.music_refill_pairs
#define spiram_adpcm_music_stream_start mb_mix.music_stream_start
#define spiram_adpcm_music_total_pairs mb_mix.music_total_pairs
#define spiram_adpcm_music_boundary_pending mb_mix.music_boundary_pending
#define spiram_adpcm_music_half_valid mb_mix.music_half_valid
#define spiram_adpcm_music_transition_pending mb_mix.music_transition_pending
#define spiram_adpcm_sfx_fifo mb_mix.sfx_fifo
#define spiram_adpcm_sfx_fifo_valid mb_mix.sfx_fifo_valid
#define spiram_adpcm_sfx_pair_terminal mb_mix.sfx_pair_terminal
#define spiram_adpcm_sfx_current_end mb_mix.sfx_current_end
#define spiram_adpcm_sfx_active mb_mix.sfx_active
#define spiram_adpcm_sfx_pending mb_mix.sfx_pending
#define spiram_adpcm_sfx_volume mb_mix.sfx_volume
#define spiram_adpcm_sfx_pending_volume mb_mix.sfx_pending_volume
#define spiram_adpcm_sfx_accumulator mb_mix.sfx_accumulator
#define spiram_adpcm_sfx_adpcm_state mb_mix.sfx_adpcm_state
#define spiram_adpcm_sfx_refill_pos mb_mix.sfx_refill_pos
#define spiram_adpcm_sfx_refill_pairs mb_mix.sfx_refill_pairs
#define spiram_adpcm_spi_enabled mb_mix.spi_enabled
#define spiram_adpcm_spi_transaction_open mb_mix.spi_transaction_open
#define spiram_adpcm_spi_fetch_valid mb_mix.spi_fetch_valid
extern volatile u8 sound_enabled;

unsigned char masterVolume=255u;
bool playSong=false;
static u8 current_song=MB_ADPCM_NO_SONG;
static u8 paused,loaded_set,cached_sets,common_ready;
static u32 adpcm_spi_base=ADPCM4_MENU_SPI_BASE;
static u8 game_theme,game_critical,game_prepared,gAudioReady,gSuspendDepth;
static TrackDef gMusicTrack;
static u8 gMusicNextSeg=NO_SEGMENT;
static u8 aux_priority,aux_tag=0xffu,aux_protect_left,aux_requested_volume,explode_cycle;

typedef struct{u32 offset;u16 pairs;u8 protect_frames,priority,first0,first1;} ClipDef;
#define PROTECT_MS(ms) ((u8)(((60U*(ms))+999U)/1000U))
#define SFXDEF(name,ms,pri) {MB_ADPCM4_SFX_##name##_OFFSET,MB_ADPCM4_SFX_##name##_PAIRS,PROTECT_MS(ms),pri,MB_ADPCM4_SFX_##name##_FIRST0,MB_ADPCM4_SFX_##name##_FIRST1}
#define VOICEDEF(name,ms,pri) {MB_ADPCM4_VOICE_##name##_OFFSET,MB_ADPCM4_VOICE_##name##_PAIRS,PROTECT_MS(ms),pri,MB_ADPCM4_VOICE_##name##_FIRST0,MB_ADPCM4_VOICE_##name##_FIRST1}
static const ClipDef sfx_defs[MB_SFX_COUNT] PROGMEM={
 SFXDEF(BELL,500,10),SFXDEF(PICKUP,220,4),SFXDEF(EXPLODE1,650,9),SFXDEF(EXPLODE2,650,9),SFXDEF(EXPLODE3,650,9),
 SFXDEF(BOUNCE,140,5),SFXDEF(KICK,250,5),SFXDEF(PLANT,70,3),SFXDEF(PAUSE,300,10),SFXDEF(SELECT,160,4),SFXDEF(BACK,160,4),
 SFXDEF(CURSOR,40,1),SFXDEF(TELEPORT,350,6),
 SFXDEF(CARTMOVE,80,2),SFXDEF(CARTSTOP,100,5),SFXDEF(JUMP,180,6),SFXDEF(APPLAUSE,1500,8),};
static const ClipDef voice_defs[MB_VOICE_COUNT] PROGMEM={
 VOICEDEF(STUCK,650,6),VOICEDEF(HURRYUP,700,10),VOICEDEF(DRAWGAME,900,10),VOICEDEF(DEATH,420,15),VOICEDEF(THROW,180,4),};

extern void WaitVsync(int count);
static void put24(volatile u8 out[3],u32 v){out[0]=(u8)v;out[1]=(u8)(v>>8);out[2]=(u8)(v>>16);}
static void copy24(volatile u8 d[3],volatile u8 s[3]){d[0]=s[0];d[1]=s[1];d[2]=s[2];}
static void get_segment(const TrackDef *t,u8 i,SegmentDef *s){memcpy_P(s,t->segments+i,sizeof(*s));}
/* ADPCM4 uses the full 0..255 master-volume range.  Leave the decoded
   streams close to unity and reserve only enough independent music+aux
   headroom to keep the fixed 8-bit saturating sum in range.  At NORMAL_VOL
   (255), music is 15/16 = 240 and SFX/voices are 7/8 = 224.  This avoids the
   old NORMAL_VOL=128 global half-scale, which discarded roughly one bit of
   post-decode amplitude resolution before the channels were mixed. */
static u8 music_gain(u8 v){return (u8)(v-(v>>4));}
static u8 aux_gain(u8 v){return (u8)(v-(v>>3));}
static u8 effective_aux_volume(void){u16 x=(u16)aux_requested_volume*(u16)masterVolume+127u;u8 v=(u8)((x+1u+(x>>8))>>8);return aux_gain(v);}
static void clear_aux_arb(void){aux_priority=0;aux_tag=0xffu;aux_protect_left=0;aux_requested_volume=0;}

static void clear_mixer_state(void){
    /* Zero both streams in one pass (spi_enabled is deliberately untouched). */
    memset((void*)&mb_mix,0,MBMIX_STREAM_BYTES);
    spiram_adpcm_music_accumulator=AUDIO_CENTER;spiram_adpcm_sfx_accumulator=AUDIO_CENTER;
    spiram_adpcm_spi_transaction_open=0;spiram_adpcm_spi_fetch_valid=0;GPIOR0=0;GPIOR1=0;
}

typedef struct{u8 sreg,epoch;} MixerGuard;
static MixerGuard lock_mixer_quiescent(void){
    MixerGuard g;
#ifdef __AVR__
    if(gAudioReady&&spiram_adpcm_spi_enabled){for(;;){u8 e=SpiRamAdpcmWaitQuiescentBoundary();u8 s=SREG,status;cli();status=GPIOR2;if((status&SPIRAM_ADPCM_EPOCH_MASK)==e){g.sreg=s;g.epoch=e;break;}SREG=s;}}
    else{g.sreg=SREG;cli();g.epoch=(u8)(GPIOR2&SPIRAM_ADPCM_EPOCH_MASK);}
#else
    g.sreg=SREG;cli();g.epoch=(u8)(GPIOR2&SPIRAM_ADPCM_EPOCH_MASK);
#endif
    return g;
}
static void finish_mixer_update(MixerGuard g,u8 epoch,u8 enable){spiram_adpcm_spi_transaction_open=0;spiram_adpcm_spi_fetch_valid=0;
#ifdef __AVR__
 PORTA|=_BV(PA4);
#endif
 GPIOR2=(u8)(epoch&SPIRAM_ADPCM_EPOCH_MASK);spiram_adpcm_spi_enabled=enable;SREG=g.sreg;}

#define MB_ADPCM_SNAP_SPI_BANK 1U
#define MB_ADPCM_SNAP_SPI_ADDR 0xD060U
typedef struct{u8 mix[MBMIX_SNAPSHOT_BYTES];u8 pm,ps,epoch;} AudioSnapshot;
typedef char MbAdpcmSnapMustFit[((MB_ADPCM_SNAP_SPI_ADDR+sizeof(AudioSnapshot))<=MB_MIDI_SPRITE_BASE)?1:-1];
static void snapshot_state(AudioSnapshot *snap){
 /* Both streams + spi_enabled, then the packed bytes / epoch held in GPIORs. */
 memcpy(snap->mix,(const void*)&mb_mix,MBMIX_SNAPSHOT_BYTES);
 snap->pm=GPIOR0;snap->ps=GPIOR1;snap->epoch=(u8)(GPIOR2&SPIRAM_ADPCM_EPOCH_MASK);
}
static void restore_state(const AudioSnapshot *snap){
 memcpy((void*)&mb_mix,snap->mix,MBMIX_SNAPSHOT_BYTES);
 GPIOR0=snap->pm;GPIOR1=snap->ps;GPIOR2=snap->epoch;spiram_adpcm_spi_transaction_open=0;spiram_adpcm_spi_fetch_valid=0;
}
static void prepare_foreground_spiram(void){
#ifdef __AVR__
 {volatile u8 s=SPSR,d=SPDR;(void)s;(void)d;}SPCR=(1<<SPE)|(1<<MSTR);SPSR=(1<<SPI2X);DDRB|=(1<<PB7)|(1<<PB5);PORTA|=_BV(PA4);DDRA|=_BV(PA4);
#endif
}
static void restore_spiram_bus(void){SpiRamSeqReadStart((u8)(adpcm_spi_base>>16),(u16)adpcm_spi_base);(void)SpiRamSeqReadU8();SpiRamSeqReadEnd();}
void MbAdpcmSuspendForSpi(void){AudioSnapshot snap;MixerGuard g;if(!gAudioReady){++gSuspendDepth;return;}if(gSuspendDepth++)return;g=lock_mixer_quiescent();snapshot_state(&snap);spiram_adpcm_spi_enabled=0;clear_mixer_state();prepare_foreground_spiram();SREG=g.sreg;SpiRamWriteFrom(MB_ADPCM_SNAP_SPI_BANK,MB_ADPCM_SNAP_SPI_ADDR,&snap,sizeof(snap));}
/* Keep gSuspendDepth non-zero until the snapshot is back in place.  The
   VSync service treats depth 0 as "mixer state is live"; previously depth hit
   0 before restore_spiram_bus()/restore_state(), so a VSync landing in that
   window saw the cleared state (music_active==0), dropped playSong and left
   the rest of a one-shot cue (e.g. TROPHY, while the WINNER glyphs load)
   permanently muted. */
void MbAdpcmResumeAfterSpi(void){AudioSnapshot snap;u8 s;if(!gSuspendDepth)return;if(gSuspendDepth>1u){--gSuspendDepth;return;}if(!gAudioReady){gSuspendDepth=0;return;}prepare_foreground_spiram();SpiRamReadInto(MB_ADPCM_SNAP_SPI_BANK,MB_ADPCM_SNAP_SPI_ADDR,&snap,sizeof(snap));restore_spiram_bus();s=SREG;cli();restore_state(&snap);
#ifdef __AVR__
 PORTA|=_BV(PA4);
#endif
 gSuspendDepth=0;SREG=s;}

static u8 next_segment_index(u8 cur){if(cur+1u<gMusicTrack.count)return (u8)(cur+1u);return gMusicTrack.loop_from;}
static void arm_following_segment_locked(u8 cur){SegmentDef n;u8 ni=next_segment_index(cur);gMusicNextSeg=ni;if(ni==NO_SEGMENT){spiram_adpcm_music_loop=0;put24(spiram_adpcm_music_stream_start,0);spiram_adpcm_music_total_pairs=0;return;}get_segment(&gMusicTrack,ni,&n);spiram_adpcm_music_loop=1;put24(spiram_adpcm_music_stream_start,adpcm_spi_base+n.offset);spiram_adpcm_music_total_pairs=n.quads;}
static void prearm_single_quad_loop(void){if(spiram_adpcm_music_current_end&&spiram_adpcm_music_loop){copy24(spiram_adpcm_music_refill_pos,spiram_adpcm_music_stream_start);spiram_adpcm_music_refill_pairs=spiram_adpcm_music_total_pairs;}}
static u8 start_track(const TrackDef *t){TrackDef td;SegmentDef s;MixerGuard g;if(!gAudioReady||!t)return 0;memcpy_P(&td,t,sizeof(td));if(!td.count)return 0;get_segment(&td,0,&s);if(!s.quads)return 0;g=lock_mixer_quiescent();spiram_adpcm_spi_enabled=0;clear_mixer_state();gMusicTrack=td;
 spiram_adpcm_music_fifo[0]=s.first0;spiram_adpcm_music_fifo[1]=s.first1;spiram_adpcm_music_fifo[2]=s.first2;spiram_adpcm_music_fifo[3]=s.first3;spiram_adpcm_music_fifo_valid=0;spiram_adpcm_music_pair_terminal=0;spiram_adpcm_music_current_end=(s.quads==1u);spiram_adpcm_music_accumulator=AUDIO_CENTER;spiram_adpcm_music_adpcm_state=0;put24(spiram_adpcm_music_refill_pos,adpcm_spi_base+s.offset+4u);spiram_adpcm_music_refill_pairs=(u16)(s.quads-1u);spiram_adpcm_music_active=1;spiram_adpcm_music_volume=music_gain(masterVolume);spiram_adpcm_music_boundary_pending=0;arm_following_segment_locked(0);prearm_single_quad_loop();clear_aux_arb();GPIOR0=s.first0;finish_mixer_update(g,0u,1u);return 1;}

static u8 requested_theme_from_cache(void){return (cached_sets&MB_ADPCM_CACHE_THEME_EXTREME)?ADPCM_THEME_EXTREME:ADPCM_THEME_BOMB;}
static void cache_theme(u8 theme){if(theme==ADPCM_THEME_EXTREME)cached_sets|=MB_ADPCM_CACHE_THEME_EXTREME;else cached_sets=(u8)(cached_sets&~MB_ADPCM_CACHE_THEME_EXTREME);}
static u8 ensure_common_and_menu(void){
 /* Pass291: every ADPCM gameplay ROM is attach-only. The dedicated INTRO ROM
    has already loaded and sanity-checked COMMON, MENU and GAME before MAP0 is
    flashed, so no gameplay ROM carries the SD bulk-loader path anymore. */
 common_ready=1;
 return (cached_sets&MB_ADPCM_CACHE_MENU)?1u:0u;
}
static u8 load_set(u8 set){u8 ok=1,bit;u32 base;MixerGuard g;u8 have=gAudioReady;
 if(set==ADPCM_SET_MENU){
   if(!ensure_common_and_menu())return 0;
   bit=MB_ADPCM_CACHE_MENU;base=ADPCM4_MENU_SPI_BASE;
 }
 else if(set==ADPCM_SET_GAME){
   if(!common_ready)return 0;
   bit=MB_ADPCM_CACHE_GAME;base=ADPCM4_GAME_SPI_BASE;
 }
 else return 0;
 if(loaded_set==set&&(cached_sets&bit)){adpcm_spi_base=base;return 1;}
 if(have){g=lock_mixer_quiescent();spiram_adpcm_spi_enabled=0;clear_mixer_state();SREG=g.sreg;}else{spiram_adpcm_spi_enabled=0;clear_mixer_state();}
 playSong=false;paused=0;current_song=MB_ADPCM_NO_SONG;clear_aux_arb();adpcm_spi_base=base;
 if(!(cached_sets&bit)) ok=0;
 if(ok)loaded_set=set;else loaded_set=ADPCM_SET_NONE;restore_spiram_bus();{u8 sr=SREG;cli();clear_mixer_state();GPIOR2=0;spiram_adpcm_spi_enabled=ok?1u:0u;sound_enabled=1;SREG=sr;}gAudioReady=ok?1u:0u;return ok;}

void MbAdpcmInit(u8 cache_mask,u8 resume_to_game){loaded_set=ADPCM_SET_NONE;
#ifdef MEGABOMBER_INTRO
 cached_sets=(u8)(cache_mask&(MB_ADPCM_CACHE_MENU|MB_ADPCM_CACHE_GAME|MB_ADPCM_CACHE_THEME_EXTREME));
#else
 /* Child ROMs trust the title loader; only the current-theme bit is variable. */
 cached_sets=(u8)(MB_ADPCM_CACHE_MENU|MB_ADPCM_CACHE_GAME|(cache_mask&MB_ADPCM_CACHE_THEME_EXTREME));
#endif
 game_theme=requested_theme_from_cache();adpcm_spi_base=ADPCM4_MENU_SPI_BASE;gAudioReady=0;gSuspendDepth=0;common_ready=0;playSong=false;paused=0;current_song=MB_ADPCM_NO_SONG;
#ifdef MEGABOMBER_INTRO
 if(BootFsSpiRamBanks()<MB_ADPCM4_SPI_REQUIRED_BANKS ||
    (cached_sets&(MB_ADPCM_CACHE_MENU|MB_ADPCM_CACHE_GAME))!=(MB_ADPCM_CACHE_MENU|MB_ADPCM_CACHE_GAME)){
   cached_sets=0;spiram_adpcm_spi_enabled=0;return;
 }
#endif
 common_ready=1;
 game_critical=0;game_prepared=0;explode_cycle=0;clear_aux_arb();spiram_adpcm_spi_enabled=0;clear_mixer_state();GPIOR2=0;sound_enabled=1;
 if(resume_to_game){if(!load_set(ADPCM_SET_GAME))loaded_set=ADPCM_SET_NONE;else game_prepared=1;}
 else if(load_set(ADPCM_SET_MENU)){game_theme=ADPCM_THEME_BOMB;cache_theme(game_theme);}else loaded_set=ADPCM_SET_NONE;}
u8 MbAdpcmReady(void){return gAudioReady&&loaded_set!=ADPCM_SET_NONE;}
u8 MbAdpcmSfxBusy(void){return (spiram_adpcm_sfx_active||spiram_adpcm_sfx_pending)?1u:0u;}
u8 MbAdpcmCacheMask(void){return cached_sets;}

static u8 song_needs_terminal_fade(void){return current_song==TITLE_SONG_OFFSET||current_song==PREGAME_SONG_OFFSET||current_song==TROPHY_SONG_OFFSET||current_song==DRAW_SONG_OFFSET;}
void MbAdpcmVsyncService(void){u8 mv;if(!gAudioReady||gSuspendDepth)return;
 if(paused||!playSong)mv=0u;
 else if(song_needs_terminal_fade()&&gMusicNextSeg==NO_SEGMENT&&spiram_adpcm_music_refill_pairs<ONESHOT_FADE_QUADS)mv=(u8)(((u16)masterVolume*spiram_adpcm_music_refill_pairs)>>8);
 else mv=masterVolume;
 /* Use one fixed headroom policy for every track/SFX combination rather than
    changing the music balance only when an explosion happens. */
 spiram_adpcm_music_volume=music_gain(mv);
 if(spiram_adpcm_sfx_active||spiram_adpcm_sfx_pending){u8 ev=effective_aux_volume();spiram_adpcm_sfx_volume=ev;spiram_adpcm_sfx_pending_volume=ev;if(aux_protect_left)aux_protect_left--;}else clear_aux_arb();
 if(spiram_adpcm_music_boundary_pending){spiram_adpcm_music_boundary_pending=0;if(gMusicNextSeg!=NO_SEGMENT)arm_following_segment_locked(gMusicNextSeg);}if(playSong&&!spiram_adpcm_music_active)playSong=false;}
void MbAdpcmService(void){}
void MbAdpcmWaitVsync(int count){while(count--){WaitVsync(1);MbAdpcmService();}}
void MbAdpcmPrepareMenu(void){(void)load_set(ADPCM_SET_MENU);game_critical=0;game_prepared=0;}
void MbAdpcmSelectMatch(void){
 /* BASE/INTRO already copied COMMON + MENU + GAME into SPI RAM. This routine
    performs no SD I/O: it only advances the alternating battle theme, records
    that theme in the resume cache flags, and points the mixer at resident GAME. */
 game_theme^=1u;cache_theme(game_theme);(void)load_set(ADPCM_SET_GAME);
 game_critical=0;game_prepared=(loaded_set==ADPCM_SET_GAME)?1u:0u;
}
void MbAdpcmPrepareMatch(u8 theme){
 (void)theme;
 if(game_prepared&&loaded_set==ADPCM_SET_GAME){game_prepared=0;game_critical=0;return;}
 game_theme^=1u;cache_theme(game_theme);(void)load_set(ADPCM_SET_GAME);game_critical=0;
}
u8 MbAdpcmTheme(void){return game_theme;}
void InitMusicPlayer(const struct PatchStruct *p){(void)p;}
void SetMasterVolume(unsigned char v){masterVolume=v;}
void StartSong(u16 song){const TrackDef *t=0;u8 id=(u8)song;current_song=id;paused=0;playSong=true;if(loaded_set==ADPCM_SET_GAME){if(id==STAGE_SONG_OFFSET){if(game_theme==ADPCM_THEME_EXTREME)t=game_critical?&track_extreme_critical:&track_extreme;else t=game_critical?&track_bomb_critical:&track_bomb;}}else{if(id==TITLE_SONG_OFFSET)t=&track_title;else if(id==SETUP_SONG_OFFSET)t=&track_setup;else if(id==PREGAME_SONG_OFFSET)t=&track_pregame;else if(id==TROPHY_SONG_OFFSET)t=&track_trophy;else if(id==DRAW_SONG_OFFSET)t=&track_draw;else if(id==MATCHWIN_SONG_OFFSET)t=&track_winner;}if(!t||!start_track(t))playSong=false;}
void StopSong(void){paused=1;playSong=false;spiram_adpcm_music_volume=0;}
void ResumeSong(void){if(spiram_adpcm_music_active){paused=0;playSong=true;spiram_adpcm_music_volume=music_gain(masterVolume);}}
void RestartSong(void){if(current_song!=MB_ADPCM_NO_SONG)StartSong(current_song);}
void MbAdpcmEnterCritical(void){if(loaded_set!=ADPCM_SET_GAME||game_critical)return;game_critical=1;if(current_song==STAGE_SONG_OFFSET)StartSong(STAGE_SONG_OFFSET);}

static u8 clip_may_start(u8 tag,u8 pri,bool retrig){if(!(spiram_adpcm_sfx_active||spiram_adpcm_sfx_pending))return 1;if(pri<aux_priority&&aux_protect_left)return 0;if(pri==aux_priority&&aux_protect_left&&!retrig)return 0;if(tag==aux_tag&&!retrig&&aux_protect_left)return 0;return 1;}
static void trigger_aux(u8 tag,const ClipDef *d,u8 volume,bool retrig){MixerGuard g;u8 ev;if(!gAudioReady||!d->pairs)return;g=lock_mixer_quiescent();spiram_adpcm_spi_enabled=0;if(!clip_may_start(tag,d->priority,retrig)){finish_mixer_update(g,g.epoch,1u);return;}spiram_adpcm_sfx_active=0;spiram_adpcm_sfx_pending=0;spiram_adpcm_sfx_volume=0;spiram_adpcm_sfx_fifo[0]=d->first0;spiram_adpcm_sfx_fifo[1]=d->first1;spiram_adpcm_sfx_fifo_valid=0;spiram_adpcm_sfx_pair_terminal=(d->pairs==1u);spiram_adpcm_sfx_current_end=(d->pairs==1u);spiram_adpcm_sfx_accumulator=AUDIO_CENTER;spiram_adpcm_sfx_adpcm_state=0;put24(spiram_adpcm_sfx_refill_pos,ADPCM4_COMMON_SPI_BASE+d->offset+2u);spiram_adpcm_sfx_refill_pairs=(u16)(d->pairs-1u);aux_requested_volume=volume;ev=effective_aux_volume();spiram_adpcm_sfx_pending_volume=ev;spiram_adpcm_sfx_pending=1;aux_priority=d->priority;aux_tag=tag;aux_protect_left=d->protect_frames;finish_mixer_update(g,g.epoch,1u);}
void MbAdpcmTriggerSfx(u8 id,u8 volume,bool retrig){ClipDef d;if(id>=MB_SFX_COUNT)return;
 memcpy_P(&d,&sfx_defs[id],sizeof(d));trigger_aux(id,&d,volume,retrig);}
void MbAdpcmTriggerVoice(u8 id,u8 volume,bool retrig){ClipDef d;if(id>=MB_VOICE_COUNT)return;memcpy_P(&d,&voice_defs[id],sizeof(d));trigger_aux((u8)(AUX_TAG_VOICE|id),&d,volume,retrig);}
void TriggerFx(unsigned char patch,unsigned char volume,bool retrig){u8 id;switch(patch){case 0:id=MB_SFX_CURSOR;break;case 3:id=(u8)(MB_SFX_EXPLODE1+(explode_cycle++%3u));retrig=false;break;case 5:id=MB_SFX_PICKUP;break;case 6:case 7:id=MB_SFX_BELL;break;case 8:id=MB_SFX_PLANT;break;case 9:case 10:id=MB_SFX_BOUNCE;break;case 11:id=MB_SFX_EXPLODE3;retrig=true;break;default:return;}MbAdpcmTriggerSfx(id,volume,retrig);}
