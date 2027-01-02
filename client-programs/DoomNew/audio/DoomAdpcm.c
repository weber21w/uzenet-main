/* Runtime ABI from RcProAm's MegaBomber-derived hybrid scanline mixer. */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include <uzebox.h>
#include <spiram.h>
#include "../DoomChain.h"
#include "../DoomSounds.h"
#include "DoomSpi.h"
#include "generated/doom_adpcm_assets.h"
#if DOOM_UZENET
#include "../DoomUzenet.h"
#endif

typedef struct {uint32_t off;uint16_t quads;uint8_t first[4];} Music;
typedef struct {uint16_t off,pairs;uint8_t first[2];} Effect;
static const Effect effects[] PROGMEM={DOOM_ADPCM_SFX};
#define STATE8(name) volatile uint8_t spiram_adpcm_##name
STATE8(music_fifo[4]);STATE8(music_fifo_valid);STATE8(music_pair_terminal);
STATE8(music_current_end);STATE8(music_active);STATE8(music_loop);STATE8(music_volume);
STATE8(music_accumulator)=128;STATE8(music_adpcm_state);STATE8(music_refill_pos[3]);
STATE8(music_refill_pairs[2]);STATE8(music_stream_start[3]);STATE8(music_total_pairs[2]);
STATE8(music_boundary_pending);STATE8(music_half_valid);STATE8(music_transition_pending);
STATE8(sfx_fifo[2]);STATE8(sfx_fifo_valid);STATE8(sfx_pair_terminal);
STATE8(sfx_current_end);STATE8(sfx_active);STATE8(sfx_pending);STATE8(sfx_volume);
STATE8(sfx_pending_volume);STATE8(sfx_accumulator)=128;STATE8(sfx_adpcm_state);
STATE8(sfx_refill_pos[3]);STATE8(sfx_refill_pairs[2]);
STATE8(spi_enabled);STATE8(spi_transaction_open);STATE8(spi_fetch_valid);
static uint8_t next_segment;
static uint8_t segment_count;
static volatile uint8_t request=255,request_volume;
static volatile uint8_t death_playing;
extern volatile uint8_t sound_enabled;
static __attribute__((noinline)) void put24(volatile uint8_t *p,uint32_t v){p[0]=v;p[1]=v>>8;p[2]=v>>16;}
static __attribute__((noinline)) void put16(volatile uint8_t *p,uint16_t v){p[0]=v;p[1]=v>>8;}
static void prearm(uint8_t n){
    Music m;
    DoomSpiReadInto(1u,DOOM_ADPCM_META_ADDR+8u+(uint16_t)n*sizeof(Music),&m,sizeof(m));
    DoomWaitHsyncWindow(300u);uint8_t sr=SREG;cli();
    put24(spiram_adpcm_music_stream_start,DOOM_ADPCM_MUSIC_BASE+m.off);
    put16(spiram_adpcm_music_total_pairs,m.quads);
    SREG=sr;
    next_segment=(uint8_t)((n+1u)%segment_count);
}
void DoomSound_Init(void){sound_enabled=1;}
void DoomSound_LevelLoaded(void){
    Music m;
    segment_count=0u;
    if(DoomChainMusicChoice()<DOOM_ADPCM_TRACK_COUNT){
        segment_count=DoomSpiReadU8(1u,DOOM_ADPCM_META_ADDR+4u);
        if(segment_count>50u)segment_count=0u;
    }
    if(segment_count){
        DoomSpiReadInto(1u,DOOM_ADPCM_META_ADDR+8u,&m,sizeof(m));
        prearm(segment_count>1u?1u:0u);
    }
    /* Keep this critical section clear of HSync; renderer/audio interrupts
     * remain enabled during every ordinary foreground SPI transaction. */
    DoomWaitHsyncWindow(800u);uint8_t sr=SREG;cli();
    spiram_adpcm_music_active=0;spiram_adpcm_spi_enabled=0;
    for(uint8_t i=0;i<4;++i)spiram_adpcm_music_fifo[i]=segment_count?m.first[i]:0u;
    put24(spiram_adpcm_music_refill_pos,segment_count?DOOM_ADPCM_MUSIC_BASE+m.off+4u:0u);
    put16(spiram_adpcm_music_refill_pairs,segment_count?m.quads-1u:0u);
    spiram_adpcm_music_fifo_valid=0;spiram_adpcm_music_current_end=0;
    spiram_adpcm_music_pair_terminal=0;spiram_adpcm_music_accumulator=128;
    spiram_adpcm_music_adpcm_state=0;spiram_adpcm_music_loop=1;
    spiram_adpcm_music_half_valid=0;spiram_adpcm_music_transition_pending=0;
    /* Decoded music peaks at 64, SFX at 48. At gains 176/255 their
     * combined excursion stays below 93, leaving over 35 PWM steps free. */
    spiram_adpcm_music_boundary_pending=0;spiram_adpcm_music_volume=segment_count?176u:0u;
    spiram_adpcm_sfx_active=0;spiram_adpcm_sfx_pending=0;spiram_adpcm_sfx_volume=0;
    request=255;death_playing=0;GPIOR0=spiram_adpcm_music_fifo[0];GPIOR1=0;GPIOR2=0;
    spiram_adpcm_music_active=(segment_count!=0u);spiram_adpcm_spi_enabled=1;SREG=sr;
}
void DoomSound_Stop(void){
    /* A LEVELS return must let a queued/playing death finish before the
     * bootloader takes the SPI bus. Keep song segment service alive too. */
    while(request==12u || request==15u ||
          (death_playing && (spiram_adpcm_sfx_active || spiram_adpcm_sfx_pending))){
        DoomSound_Pump();WaitVsync(1u);
    }
    DoomWaitHsyncWindow(160u);uint8_t sr=SREG;cli();
    spiram_adpcm_music_active=0;spiram_adpcm_music_volume=0;
    spiram_adpcm_sfx_active=0;spiram_adpcm_sfx_pending=0;spiram_adpcm_sfx_volume=0;
    request=255;death_playing=0;spiram_adpcm_spi_enabled=0;PORTA|=_BV(PA4);SREG=sr;
}
#if DOOM_ENABLE_SFX
void DoomSound_Play(uint8_t id,uint8_t volume){
    /* Protect queued deaths and the complete active/pending sample, including
     * against another death. The mixer clears active at natural completion. */
    if(request==12u || request==15u)return;
    if(death_playing && (spiram_adpcm_sfx_active || spiram_adpcm_sfx_pending))return;
    if(id>=1u && id<=3u && (request!=255u || spiram_adpcm_sfx_active || spiram_adpcm_sfx_pending))return;
    if(request!=255 && request>3u && request>id && id!=12u && id!=15u)return;
    request_volume=volume;request=id;
}
#endif
void DoomSound_Pump(void){
#if DOOM_UZENET
    DoomNetPoll();
#endif
    if(spiram_adpcm_music_boundary_pending){
        spiram_adpcm_music_boundary_pending=0;
        prearm(next_segment); /* Long segment gives foreground ample time. */
    }
}
/* Kernel VSYNC service owns all multi-byte cursor/descriptor changes. */
void MbAdpcmVsyncService(void){
    /* Phase 2 has issued the SFX read; phase 3 still owns its cursor and
     * FIFO. Replacing them here would let that read overwrite the new
     * effect's first pair before phase 7 activates it. Keep the request
     * queued for the next VSYNC, after the old read has completed.
     * GPIOR2 holds the next phase (the dispatch table is rotated by one).
     * The decoder also runs on VSYNC lines, so each start below repeats this
     * test and retires the old effect with interrupts off. */
    if((GPIOR2&7u)==3u)return;
    uint8_t id=request;request=255;
    /* Recheck here as a foreground request can straddle the interrupt that
     * starts a queued death. Drop it rather than restart the protected lane. */
    if(death_playing && (spiram_adpcm_sfx_active || spiram_adpcm_sfx_pending)){
        return;
    }
    if(id>=1u && id<=3u && (spiram_adpcm_sfx_active || spiram_adpcm_sfx_pending)){
        return;
    }
    if(id<DOOM_ADPCM_SFX_COUNT){
        const Effect *e=effects+id;uint16_t pairs=pgm_read_word(&e->pairs);
        uint8_t sr=SREG;cli();
        if((GPIOR2&7u)==3u){if(request==255u)request=id;SREG=sr;return;}
        spiram_adpcm_sfx_active=0;spiram_adpcm_sfx_pending=0;spiram_adpcm_sfx_volume=0;
        SREG=sr;
        spiram_adpcm_sfx_fifo[0]=pgm_read_byte(e->first);
        spiram_adpcm_sfx_fifo[1]=pgm_read_byte(e->first+1);
        spiram_adpcm_sfx_fifo_valid=0;spiram_adpcm_sfx_pair_terminal=(pairs<=1u);
        spiram_adpcm_sfx_current_end=(pairs<=1u);spiram_adpcm_sfx_accumulator=128;
        spiram_adpcm_sfx_adpcm_state=0;put24(spiram_adpcm_sfx_refill_pos,DOOM_ADPCM_SPI_BASE+pgm_read_word(&e->off)+2u);
        put16(spiram_adpcm_sfx_refill_pairs,pairs-1u);
        spiram_adpcm_sfx_pending_volume=request_volume;death_playing=(id==12u || id==15u);
        spiram_adpcm_sfx_pending=1;
    }
}
