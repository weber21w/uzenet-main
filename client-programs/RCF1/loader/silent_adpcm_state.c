#include <avr/io.h>
#include <avr/interrupt.h>
#include <stdint.h>
#include <uzebox.h>

/*
 * Timing/state companion for MegaBomber's exact ADPCM4 scanline mixer.
 *
 * The loader deliberately uses MegaBomber's hardware-proven 224/62-cycle
 * parent-ROM mixer, but it does not play audio.  These are the exact state
 * symbols consumed by soundMixerSpiRamAdpcm4.s, held permanently inactive.
 */
volatile u8 spiram_adpcm_music_fifo[4];
volatile u8 spiram_adpcm_music_fifo_valid;
volatile u8 spiram_adpcm_music_pair_terminal;
volatile u8 spiram_adpcm_music_current_end;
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
volatile u8 spiram_adpcm_music_half_valid;
volatile u8 spiram_adpcm_music_transition_pending;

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

/* The exact MegaBomber mixer jumps here from MixSound() once per field. */
void MbAdpcmVsyncService(void){ }

void RcLoaderAudioSilenceInit(void){
    u8 sr=SREG;
    cli();
    spiram_adpcm_music_fifo_valid=0;
    spiram_adpcm_music_pair_terminal=0;
    spiram_adpcm_music_current_end=0;
    spiram_adpcm_music_active=0;
    spiram_adpcm_music_loop=0;
    spiram_adpcm_music_volume=0;
    spiram_adpcm_music_accumulator=128;
    spiram_adpcm_music_adpcm_state=0;
    spiram_adpcm_music_refill_pairs=0;
    spiram_adpcm_music_total_pairs=0;
    spiram_adpcm_music_boundary_pending=0;
    spiram_adpcm_music_half_valid=0;
    spiram_adpcm_music_transition_pending=0;

    spiram_adpcm_sfx_fifo_valid=0;
    spiram_adpcm_sfx_pair_terminal=0;
    spiram_adpcm_sfx_current_end=0;
    spiram_adpcm_sfx_active=0;
    spiram_adpcm_sfx_pending=0;
    spiram_adpcm_sfx_volume=0;
    spiram_adpcm_sfx_pending_volume=0;
    spiram_adpcm_sfx_accumulator=128;
    spiram_adpcm_sfx_adpcm_state=0;
    spiram_adpcm_sfx_refill_pairs=0;

    spiram_adpcm_spi_enabled=0;
    spiram_adpcm_spi_transaction_open=0;
    spiram_adpcm_spi_fetch_valid=0;
    GPIOR0=0;
    GPIOR1=0;
    GPIOR2=0;
    OCR2A=128;
    sound_enabled=0;
    SREG=sr;
}
