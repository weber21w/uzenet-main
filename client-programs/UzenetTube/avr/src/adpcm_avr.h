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
} AdpcmDecoderAvr;

void adpcm_avr_reset(AdpcmDecoderAvr *dec);

/* Decode one 4-bit nibble -> 8-bit unsigned Uzebox PWM sample */
uint8_t adpcm_avr_decode_nibble(AdpcmDecoderAvr *dec, uint8_t nibble);

/* Decode `nbytes` of packed ADPCM from SRAM buffer (zero SPI access!) */
void adpcm_avr_decode_from_mem(
    AdpcmDecoderAvr *dec,
    const uint8_t *src,
    uint16_t nbytes,
    uint8_t has_sync,
    volatile uint8_t *audio_ring,
    volatile uint16_t *audio_wpos
);

/*
 * Decode `nbytes` of packed ADPCM directly from SPI RAM ring into the circular
 * internal SRAM audio_ring (size AUDIO_RING_SIZE, mask AUDIO_RING_MASK).
 */
void adpcm_avr_decode_from_spiram(
    AdpcmDecoderAvr *dec,
    SpiRamRing *ring,
    uint16_t nbytes,
    uint8_t has_sync,
    volatile uint8_t *audio_ring,
    volatile uint16_t *audio_wpos
);

#endif /* ADPCM_AVR_H */
