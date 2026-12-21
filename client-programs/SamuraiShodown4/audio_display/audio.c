/* MegaBomber/RcProAm ADPCM runtime adaptation: descriptor service only. */
#include <uzebox.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include "audio_assets.h"
#include "bus.h"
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


typedef struct {u32 address;u16 quads;} Segment;
static const Segment segments[] PROGMEM=AUDIO_SEGMENTS;
static u8 next_segment;
volatile u16 audio_boundaries,audio_effects;
static void put24(volatile u8 *p,u32 a){p[0]=a;p[1]=a>>8;p[2]=a>>16;}
static void put16(volatile u8 *p,u16 a){p[0]=a;p[1]=a>>8;}
static void prearm(u8 n){
    put24(spiram_adpcm_music_stream_start,pgm_read_dword(&segments[n].address));
    put16(spiram_adpcm_music_total_pairs,pgm_read_word(&segments[n].quads));
}
void AudioStart(void){
    spiram_adpcm_music_accumulator=128;
    spiram_adpcm_sfx_accumulator=128;
    GPIOR0=0;GPIOR1=0;GPIOR2=0;
    put24(spiram_adpcm_music_refill_pos,pgm_read_dword(&segments[0].address));
    put16(spiram_adpcm_music_refill_pairs,pgm_read_word(&segments[0].quads));
    prearm(1);next_segment=2;
    spiram_adpcm_music_volume=192;
    spiram_adpcm_music_loop=1;
    spiram_adpcm_music_active=1;
    spiram_adpcm_spi_enabled=1;
}
void MbAdpcmVsyncService(void){
    if(spiram_adpcm_music_boundary_pending){
        spiram_adpcm_music_boundary_pending=0;audio_boundaries++;
        prearm(next_segment);
        if(++next_segment>=AUDIO_SEGMENT_COUNT)next_segment=AUDIO_LOOP_FROM;
    }
}
void AudioEffect(void){
    if(spiram_adpcm_sfx_active||spiram_adpcm_sfx_pending)return;
    AudioBusWait(500);
    u8 saved=SREG;cli();
    spiram_adpcm_sfx_fifo[0]=AUDIO_SFX_FIRST0;
    spiram_adpcm_sfx_fifo[1]=AUDIO_SFX_FIRST1;
    spiram_adpcm_sfx_fifo_valid=0;
    spiram_adpcm_sfx_pair_terminal=0;
    spiram_adpcm_sfx_current_end=0;
    spiram_adpcm_sfx_adpcm_state=0;
    spiram_adpcm_sfx_accumulator=128;
    put24(spiram_adpcm_sfx_refill_pos,AUDIO_SFX_OFFSET+2);
    put16(spiram_adpcm_sfx_refill_pairs,AUDIO_SFX_PAIRS-1);
    spiram_adpcm_sfx_pending_volume=192;
    spiram_adpcm_sfx_pending=1;audio_effects++;
    SREG=saved;
}
