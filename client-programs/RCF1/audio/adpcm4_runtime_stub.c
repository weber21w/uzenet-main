#include <stdint.h>

/* Minimal silent runtime backing the exact MegaBomber pass-240-derived
 * scanline mixer.  These symbols intentionally match the production mixer
 * ABI so the real MegaBomber ADPCM4 runtime can replace this file later. */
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

void MbAdpcmVsyncService(void){
    /* Silent smoke-test runtime. */
}
