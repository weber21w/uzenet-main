#ifndef SPIRAM_ADPCM_STATE_H
#define SPIRAM_ADPCM_STATE_H

/* Byte layout shared by adpcm_audio.c and the cycle-counted assembly mixer.
 * Keep this packed and byte-addressable: assembly uses these exact offsets. */
#define MB_ADPCM_OFF_MUSIC_FIFO               0
#define MB_ADPCM_OFF_MUSIC_FIFO_VALID         2
#define MB_ADPCM_OFF_MUSIC_PAIR_TERMINAL      3
#define MB_ADPCM_OFF_MUSIC_CURRENT_END        4
#define MB_ADPCM_OFF_MUSIC_LOOP_RESET_PENDING 5
#define MB_ADPCM_OFF_MUSIC_ACTIVE             6
#define MB_ADPCM_OFF_MUSIC_LOOP               7
#define MB_ADPCM_OFF_MUSIC_VOLUME             8
#define MB_ADPCM_OFF_MUSIC_ACCUMULATOR        9
#define MB_ADPCM_OFF_MUSIC_ADPCM_STATE       10
#define MB_ADPCM_OFF_MUSIC_REFILL_POS        11
#define MB_ADPCM_OFF_MUSIC_REFILL_PAIRS      14
#define MB_ADPCM_OFF_MUSIC_STREAM_START      16
#define MB_ADPCM_OFF_MUSIC_TOTAL_PAIRS       19
#define MB_ADPCM_OFF_MUSIC_BOUNDARY_PENDING  21
#define MB_ADPCM_OFF_SFX_FIFO                 22
#define MB_ADPCM_OFF_SFX_FIFO_VALID           24
#define MB_ADPCM_OFF_SFX_PAIR_TERMINAL        25
#define MB_ADPCM_OFF_SFX_CURRENT_END          26
#define MB_ADPCM_OFF_SFX_ACTIVE               27
#define MB_ADPCM_OFF_SFX_PENDING              28
#define MB_ADPCM_OFF_SFX_VOLUME               29
#define MB_ADPCM_OFF_SFX_PENDING_VOLUME       30
#define MB_ADPCM_OFF_SFX_ACCUMULATOR          31
#define MB_ADPCM_OFF_SFX_ADPCM_STATE          32
#define MB_ADPCM_OFF_SFX_REFILL_POS           33
#define MB_ADPCM_OFF_SFX_REFILL_PAIRS         36
#define MB_ADPCM_OFF_SPI_ENABLED              38
#define MB_ADPCM_OFF_SPI_TRANSACTION_OPEN     39
#define MB_ADPCM_OFF_SPI_FETCH_VALID          40
#define MB_ADPCM_STATE_BYTES                  41

#ifndef __ASSEMBLER__
#include <stdint.h>
typedef struct __attribute__((packed)){
    uint8_t music_fifo[2];
    uint8_t music_fifo_valid;
    uint8_t music_pair_terminal;
    uint8_t music_current_end;
    uint8_t music_loop_reset_pending;
    uint8_t music_active;
    uint8_t music_loop;
    uint8_t music_volume;
    uint8_t music_accumulator;
    uint8_t music_adpcm_state;
    uint8_t music_refill_pos[3];
    uint16_t music_refill_pairs;
    uint8_t music_stream_start[3];
    uint16_t music_total_pairs;
    uint8_t music_boundary_pending;
    uint8_t sfx_fifo[2];
    uint8_t sfx_fifo_valid;
    uint8_t sfx_pair_terminal;
    uint8_t sfx_current_end;
    uint8_t sfx_active;
    uint8_t sfx_pending;
    uint8_t sfx_volume;
    uint8_t sfx_pending_volume;
    uint8_t sfx_accumulator;
    uint8_t sfx_adpcm_state;
    uint8_t sfx_refill_pos[3];
    uint16_t sfx_refill_pairs;
    uint8_t spi_enabled;
    uint8_t spi_transaction_open;
    uint8_t spi_fetch_valid;
} SpiramAdpcmState;
typedef char SpiramAdpcmStateSizeCheck[(sizeof(SpiramAdpcmState)==MB_ADPCM_STATE_BYTES)?1:-1];
#endif

#endif
