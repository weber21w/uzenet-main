/*
 * UNOS pass 5: real ADPCM4 playback with VBlank SPI prefetch.
 *
 * The active scanline mixer never touches external SPI for compressed audio.
 * Once per VSYNC, MbAdpcmVsyncService() refreshes a 256-byte AVR-SRAM ring
 * from SPI RAM.  The real MegaBomber ADPCM4 decoder then consumes that ring
 * at HSync rate while video has exclusive SPI ownership.
 */
#include <avr/io.h>
#include <stdint.h>
#include <uzebox.h>
#include <spiram.h>
#include "audio_test.h"

typedef uint8_t u8;
typedef uint16_t u16;

volatile u8 spiram_adpcm_music_fifo[4];
volatile u8 spiram_adpcm_music_fifo_valid;
volatile u8 spiram_adpcm_music_pair_terminal;
volatile u8 spiram_adpcm_music_current_end;
volatile u8 spiram_adpcm_music_active;
volatile u8 spiram_adpcm_music_loop;
volatile u8 spiram_adpcm_music_volume;
volatile u8 spiram_adpcm_music_accumulator=128;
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
volatile u8 spiram_adpcm_sfx_accumulator=128;
volatile u8 spiram_adpcm_sfx_adpcm_state;
volatile u8 spiram_adpcm_sfx_refill_pos[3];
volatile u16 spiram_adpcm_sfx_refill_pairs;

/* Kept for ABI compatibility with the MegaBomber state machine.  In UNOS
 * pass 5, "enabled" means the prefetched SRAM source is ready; it does NOT
 * mean the active raster may use hardware SPI. */
volatile u8 spiram_adpcm_spi_enabled;
volatile u8 spiram_adpcm_spi_transaction_open;
volatile u8 spiram_adpcm_spi_fetch_valid;

extern volatile u8 sound_enabled;
static volatile u8 uos_audio_ready;

/* 32 decoded samples return the adaptive decoder exactly to state=0,
 * accumulator=128.  Repetition is therefore genuinely seamless with no
 * predictor reset. At 253 HSync audio samples/frame * 60 Hz this is about
 * 474 Hz. Packed symbols are low nibble first, matching the mixer. */
static u8 uos_audio_seed[UOS_AUDIO_SEED_BYTES]={
    0x57,0x42,0x22,0x22,0xb2,0xbd,0xbd,0xac,
    0xbc,0xba,0xea,0x88,0x25,0x22,0x22,0x02
};

void UosAudioInstallTestTone(void){
    u16 a=UOS_AUDIO_SPI_ADDR;
    u8 i;
    for(i=0;i<(UOS_AUDIO_RING_BYTES/UOS_AUDIO_SEED_BYTES);i++){
        SpiRamWriteFrom(UOS_AUDIO_SPI_BANK,a,uos_audio_seed,UOS_AUDIO_SEED_BYTES);
        a=(u16)(a+UOS_AUDIO_SEED_BYTES);
    }
}

static void prefetch_audio_ring(void){
    SpiRamReadInto(UOS_AUDIO_SPI_BANK,UOS_AUDIO_SPI_ADDR,
                   (void*)uzos_audio_ring,UOS_AUDIO_RING_BYTES);
}

void UosAudioInit(void){
    u8 i;

    prefetch_audio_ring();

    for(i=0;i<4;i++) spiram_adpcm_music_fifo[i]=uzos_audio_ring[i];
    spiram_adpcm_music_fifo_valid=0;
    spiram_adpcm_music_pair_terminal=0;
    spiram_adpcm_music_current_end=0;
    spiram_adpcm_music_active=1;
    spiram_adpcm_music_loop=0;
    spiram_adpcm_music_volume=UOS_AUDIO_VOLUME;
    spiram_adpcm_music_accumulator=128;
    spiram_adpcm_music_adpcm_state=0;
    spiram_adpcm_music_refill_pairs=0xffffu;
    spiram_adpcm_music_total_pairs=0xffffu;
    spiram_adpcm_music_boundary_pending=0;
    spiram_adpcm_music_half_valid=0;
    spiram_adpcm_music_transition_pending=0;

    /* Current quad occupies bytes 0..3. The first active refill must begin at
     * byte 4. The uint8_t index naturally wraps at 256. */
    uzos_audio_read_index=4;
    GPIOR0=spiram_adpcm_music_fifo[0];

    spiram_adpcm_sfx_fifo[0]=spiram_adpcm_sfx_fifo[1]=0;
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
    GPIOR1=0;

    spiram_adpcm_spi_transaction_open=0;
    spiram_adpcm_spi_fetch_valid=0;
    spiram_adpcm_spi_enabled=1;
    GPIOR2=0;
    sound_enabled=1;
    uos_audio_ready=1;
}

void MbAdpcmVsyncService(void){
    if(!uos_audio_ready) return;
    /* Video pre-arm is disabled outside the active custom raster, and the
     * HSync mixer itself performs no external-SPI audio access. Therefore this
     * foreground burst may safely be interrupted by blanking HSync pulses. */
    prefetch_audio_ring();

    /* This proof has an effectively endless stream. Keep the legacy refill
     * counter away from zero without disturbing decoder/predictor state. */
    spiram_adpcm_music_refill_pairs=0xffffu;
    spiram_adpcm_spi_enabled=1;
}
