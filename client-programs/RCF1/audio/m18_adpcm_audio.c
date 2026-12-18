#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include "title_adpcm4.h"
#include "m18_adpcm_audio.h"
#include "../rcproam_spimap.h"

typedef struct { uint32_t off; uint16_t pairs;  } AdRec;
static const AdRec music_segments[M18_ADPCM_SEG_COUNT] PROGMEM={ M18_ADPCM_SEGMENT_RUNTIME_INIT };
static const AdRec sfx_segments[M18_ADPCM_SFX_COUNT] PROGMEM={ M18_ADPCM_SFX_RUNTIME_INIT };
static const uint8_t sfx_first[M18_ADPCM_SFX_COUNT][2] PROGMEM={ M18_ADPCM_SFX_FIRST_INIT };

volatile uint8_t spiram_adpcm_music_fifo[4];
volatile uint8_t spiram_adpcm_music_fifo_valid;
volatile uint8_t spiram_adpcm_music_pair_terminal;
volatile uint8_t spiram_adpcm_music_current_end;
volatile uint8_t spiram_adpcm_music_active;
volatile uint8_t spiram_adpcm_music_loop;
volatile uint8_t spiram_adpcm_music_volume;
volatile uint8_t spiram_adpcm_music_accumulator=128;
volatile uint8_t spiram_adpcm_music_adpcm_state;
volatile uint8_t spiram_adpcm_music_refill_pos[3];
volatile uint8_t spiram_adpcm_music_refill_pairs[2];
volatile uint8_t spiram_adpcm_music_stream_start[3];
volatile uint8_t spiram_adpcm_music_total_pairs[2];
volatile uint8_t spiram_adpcm_music_boundary_pending;
volatile uint8_t spiram_adpcm_music_half_valid;
volatile uint8_t spiram_adpcm_music_transition_pending;

volatile uint8_t spiram_adpcm_sfx_fifo[2];
volatile uint8_t spiram_adpcm_sfx_fifo_valid;
volatile uint8_t spiram_adpcm_sfx_pair_terminal;
volatile uint8_t spiram_adpcm_sfx_current_end;
volatile uint8_t spiram_adpcm_sfx_active;
volatile uint8_t spiram_adpcm_sfx_pending;
volatile uint8_t spiram_adpcm_sfx_volume;
volatile uint8_t spiram_adpcm_sfx_pending_volume;
volatile uint8_t spiram_adpcm_sfx_accumulator=128;
volatile uint8_t spiram_adpcm_sfx_adpcm_state;
volatile uint8_t spiram_adpcm_sfx_refill_pos[3];
volatile uint8_t spiram_adpcm_sfx_refill_pairs[2];

volatile uint8_t spiram_adpcm_spi_enabled;
volatile uint8_t spiram_adpcm_spi_transaction_open;
volatile uint8_t spiram_adpcm_spi_fetch_valid;

static uint8_t prearm_index;
static uint8_t music_first,music_end;
static uint8_t engine_requested_tier=M18_AUDIO_ENGINE_OFF;
static uint8_t sfx_is_engine;

static uint32_t rec_off(const AdRec *r){ return pgm_read_dword(&r->off); }
static uint16_t rec_pairs(const AdRec *r){ return pgm_read_word(&r->pairs); }
static void put24(volatile uint8_t p[3],uint32_t v){
    v+=M18_AUDIO_SPI_BASE;
    p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8); p[2]=(uint8_t)(v>>16);
}
static void put16(volatile uint8_t p[2],uint16_t v){ p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8); }
static void set_prearm(uint8_t i){
    const AdRec *r=&music_segments[i];
    put24(spiram_adpcm_music_stream_start,rec_off(r));
    put16(spiram_adpcm_music_total_pairs,rec_pairs(r));
}
static void clear_runtime(void){
    spiram_adpcm_music_fifo_valid=0; spiram_adpcm_music_pair_terminal=0;
    spiram_adpcm_music_current_end=0; spiram_adpcm_music_active=0;
    spiram_adpcm_music_loop=1; spiram_adpcm_music_volume=0;
    spiram_adpcm_music_accumulator=128; spiram_adpcm_music_adpcm_state=0;
    spiram_adpcm_music_boundary_pending=0; spiram_adpcm_music_half_valid=0;
    spiram_adpcm_music_transition_pending=0;
    spiram_adpcm_sfx_fifo_valid=0; spiram_adpcm_sfx_pair_terminal=0;
    spiram_adpcm_sfx_current_end=0; spiram_adpcm_sfx_active=0;
    spiram_adpcm_sfx_pending=0; spiram_adpcm_sfx_volume=0;
    spiram_adpcm_sfx_pending_volume=255; spiram_adpcm_sfx_accumulator=128;
    spiram_adpcm_sfx_adpcm_state=0;
    engine_requested_tier=M18_AUDIO_ENGINE_OFF;
    sfx_is_engine=0;
    spiram_adpcm_spi_transaction_open=0; spiram_adpcm_spi_fetch_valid=0;
    spiram_adpcm_spi_enabled=0;
    GPIOR0=0; GPIOR1=0; GPIOR2=0;
    PORTA|=_BV(PA4);
}

void M18AudioPlayMusic(uint8_t race){
    RcpWaitHsyncWindow(700u);       /* Pass225: keep cli() clear of HSync */
    uint8_t s=SREG; cli();
    clear_runtime();
    music_first=race?M18_ADPCM_MENU_SEG_COUNT:0u;
    music_end=race?M18_ADPCM_SEG_COUNT:M18_ADPCM_MENU_SEG_COUNT;
    const AdRec *cur=&music_segments[music_first];
    put24(spiram_adpcm_music_refill_pos,rec_off(cur));
    put16(spiram_adpcm_music_refill_pairs,rec_pairs(cur));
    set_prearm(music_first+1u);
    prearm_index=music_first+2u;
    spiram_adpcm_music_volume=255;
    spiram_adpcm_music_active=1;
    spiram_adpcm_spi_enabled=1;
    SREG=s;
}
void M18AudioStop(void){
    RcpWaitHsyncWindow(120u);
    uint8_t s=SREG; cli();
    spiram_adpcm_music_volume=0; spiram_adpcm_music_active=0;
    spiram_adpcm_sfx_volume=0; spiram_adpcm_sfx_active=0;
    engine_requested_tier=M18_AUDIO_ENGINE_OFF;
    sfx_is_engine=0;
    spiram_adpcm_spi_enabled=0; PORTA|=_BV(PA4);
    SREG=s;
}
static uint8_t sfx_lane_busy(void){
    return (uint8_t)(spiram_adpcm_sfx_active|spiram_adpcm_sfx_pending);
}

/* Arm the shared player-effects/engine voice. The engine uses the same lane at
 * low volume; a player effect replaces it, then foreground service restarts
 * the requested motor tier after the effect finishes. */
static void arm_sfx(uint8_t id,uint8_t volume,uint8_t engine){
    const AdRec *r=&sfx_segments[id];
    uint16_t pairs=rec_pairs(r);
    uint8_t b0=pgm_read_byte(&sfx_first[id][0]);
    uint8_t b1=pgm_read_byte(&sfx_first[id][1]);
    uint32_t off=rec_off(r)+2u;
    uint8_t term=(uint8_t)(pairs<=1u);
    uint8_t s=SREG; cli();
    spiram_adpcm_sfx_active=0u; spiram_adpcm_sfx_pending=0u; spiram_adpcm_sfx_volume=0u;
    spiram_adpcm_sfx_fifo[0]=b0; spiram_adpcm_sfx_fifo[1]=b1;
    spiram_adpcm_sfx_fifo_valid=0u;
    spiram_adpcm_sfx_pair_terminal=term; spiram_adpcm_sfx_current_end=term;
    spiram_adpcm_sfx_accumulator=128u; spiram_adpcm_sfx_adpcm_state=0u;
    put24(spiram_adpcm_sfx_refill_pos,off);
    put16(spiram_adpcm_sfx_refill_pairs,(uint16_t)(pairs-1u));
    spiram_adpcm_sfx_pending_volume=volume;
    spiram_adpcm_sfx_pending=1u;
    SREG=s;
    sfx_is_engine=engine;
}

uint8_t M18AudioTriggerSfx(uint8_t id){
    /* Slots 0-1 and 5 are one-shots; 2-4 are engine loops. */
    if((id>=M18_AUDIO_SFX_ENGINE_LOW && id<=M18_AUDIO_SFX_ENGINE_HIGH) || id>=M18_ADPCM_SFX_COUNT) return 0u;
    /* Keep the short foreground critical section clear of HSync. */
    RcpWaitHsyncWindow(160u);
    arm_sfx(id,255u,0u);
    return 1u;
}

uint8_t M18AudioSfxBusy(void){
    return (uint8_t)(sfx_lane_busy() && !sfx_is_engine);
}
void M18AudioPlayCue(uint8_t id){
    M18AudioStop(); spiram_adpcm_spi_enabled=1;
    M18AudioTriggerSfx(id);
}

void M18AudioSetEngineTier(uint8_t tier){
    if(tier>M18_AUDIO_SFX_ENGINE_HIGH) tier=M18_AUDIO_ENGINE_OFF;
    engine_requested_tier=tier;
}

void M18AudioEngineService(void){
    if(engine_requested_tier==M18_AUDIO_ENGINE_OFF){
        if(sfx_is_engine){
            RcpWaitHsyncWindow(160u);
            uint8_t s=SREG; cli();
            spiram_adpcm_sfx_active=0u; spiram_adpcm_sfx_pending=0u;
            spiram_adpcm_sfx_volume=0u; spiram_adpcm_sfx_current_end=0u;
            spiram_adpcm_sfx_fifo_valid=0u;
            SREG=s;
            sfx_is_engine=0u;
        }
        return;
    }

    if(sfx_is_engine){
        if(sfx_lane_busy()) return; /* switch tiers at the loop boundary */
        sfx_is_engine=0u;
    }else if(sfx_lane_busy()){
        return; /* player skid and impact sounds own this lane */
    }

    RcpWaitHsyncWindow(160u);
    arm_sfx(engine_requested_tier,48u,1u);
}

/* Called by the stock MegaBomber mixer once per frame.  No SPI transfer occurs
 * here: it only advances the next-segment descriptor after the scanline mixer
 * reports a clean segment boundary. */
void MbAdpcmVsyncService(void){
    if(spiram_adpcm_music_boundary_pending){
        spiram_adpcm_music_boundary_pending=0;
        set_prearm(prearm_index);
        prearm_index++;
        if(prearm_index>=music_end) prearm_index=music_first;
    }
}
