/*
 * adpcm_avr.h - Compact 4-bit IMA-ADPCM decoder for ATmega644 (PROGMEM tables).
 */
#ifndef ADPCM_AVR_H
#define ADPCM_AVR_H

#include <stdint.h>
#include "spiram_ring.h"

typedef struct {
    int16_t predictor;
    int8_t  index;
    uint8_t prev_u8;  /* Last output PWM byte for 7.87 kHz -> 15.73 kHz linear interpolation */
} AdpcmDecoderAvr;

void adpcm_avr_reset(AdpcmDecoderAvr *dec);

/* Decode one 4-bit nibble -> 8-bit unsigned Uzebox PWM sample */
uint8_t adpcm_avr_decode_nibble(AdpcmDecoderAvr *dec, uint8_t nibble);

/* Decode `nbytes` of packed ADPCM from SRAM buffer (zero SPI access!).
 * If `half_rate` is non-zero, linearly upsamples 2x (7,867 Hz -> 15,734 Hz). */
void adpcm_avr_decode_from_mem_ex(
    AdpcmDecoderAvr *dec,
    const uint8_t *src,
    uint16_t nbytes,
    uint8_t has_sync,
    uint8_t half_rate,
    volatile uint8_t *audio_ring,
    volatile uint16_t *audio_wpos
);

static inline void adpcm_avr_decode_from_mem(
    AdpcmDecoderAvr *dec,
    const uint8_t *src,
    uint16_t nbytes,
    uint8_t has_sync,
    volatile uint8_t *audio_ring,
    volatile uint16_t *audio_wpos
) {
    adpcm_avr_decode_from_mem_ex(dec, src, nbytes, has_sync, 0, audio_ring, audio_wpos);
}

/*
 * Decode `nbytes` of packed ADPCM directly from SPI RAM ring into the circular
 * internal SRAM audio_ring (size AUDIO_RING_SIZE, mask AUDIO_RING_MASK).
 * If `half_rate` is non-zero, linearly upsamples 2x (7,867 Hz -> 15,734 Hz).
 */
void adpcm_avr_decode_from_spiram_ex(
    AdpcmDecoderAvr *dec,
    SpiRamRing *ring,
    uint16_t nbytes,
    uint8_t has_sync,
    uint8_t half_rate,
    volatile uint8_t *audio_ring,
    volatile uint16_t *audio_wpos
);

static inline void adpcm_avr_decode_from_spiram(
    AdpcmDecoderAvr *dec,
    SpiRamRing *ring,
    uint16_t nbytes,
    uint8_t has_sync,
    volatile uint8_t *audio_ring,
    volatile uint16_t *audio_wpos
) {
    adpcm_avr_decode_from_spiram_ex(dec, ring, nbytes, has_sync, 0, audio_ring, audio_wpos);
}

#endif /* ADPCM_AVR_H */
