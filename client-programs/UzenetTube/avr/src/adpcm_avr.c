/*
 * adpcm_avr.c - Bit-exact 4-bit IMA-ADPCM decoder for ATmega644 (15.734 kHz -> 8-bit PWM).
 */
#include "adpcm_avr.h"
#include "uzenettube_config.h"

#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(addr) (*(const uint8_t *)(addr))
#define pgm_read_word(addr) (*(const uint16_t *)(addr))
#endif

static const int8_t IMA_IDX_TBL[16] PROGMEM = {
    -1, -1, -1, -1, 2, 4, 6, 8,
    -1, -1, -1, -1, 2, 4, 6, 8
};

static const int16_t IMA_STEP_TBL[89] PROGMEM = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17,
    19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
    337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
    5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};

void adpcm_avr_reset(AdpcmDecoderAvr *dec) {
    dec->predictor = 0;
    dec->index = 0;
    dec->prev_u8 = 128;
}

static inline __attribute__((always_inline)) uint8_t decode_nibble_fast(
    int16_t *pred_io,
    int8_t *idx_io,
    uint8_t nibble
) {
    uint16_t step = (uint16_t)pgm_read_word(&IMA_STEP_TBL[(uint8_t)(*idx_io)]);
    uint16_t vpdiff = step >> 3;
    if (nibble & 4) vpdiff += step;
    if (nibble & 2) vpdiff += (step >> 1);
    if (nibble & 1) vpdiff += (step >> 2);

    int16_t pred = *pred_io;
    if (nibble & 8) {
        /* 16-bit saturating subtract without 32-bit math: check pred - vpdiff < -32768 */
        uint16_t dist_to_min = (uint16_t)(pred - (-32768));
        if (vpdiff >= dist_to_min) {
            pred = -32768;
        } else {
            pred = (int16_t)(pred - (int16_t)vpdiff);
        }
    } else {
        /* 16-bit saturating add without 32-bit math: check pred + vpdiff > 32767 */
        uint16_t dist_to_max = (uint16_t)(32767 - pred);
        if (vpdiff >= dist_to_max) {
            pred = 32767;
        } else {
            pred = (int16_t)(pred + (int16_t)vpdiff);
        }
    }
    *pred_io = pred;

    int8_t idx = (int8_t)(*idx_io + (int8_t)pgm_read_byte(&IMA_IDX_TBL[nibble & 0x0F]));
    if (idx < 0) idx = 0;
    else if (idx > 88) idx = 88;
    *idx_io = idx;

    /* Convert signed 16-bit PCM -> 8-bit unsigned Uzebox PWM */
    return (uint8_t)(((uint8_t)((uint16_t)pred >> 8)) ^ 0x80u);
}

uint8_t adpcm_avr_decode_nibble(AdpcmDecoderAvr *dec, uint8_t nibble) {
    return decode_nibble_fast(&dec->predictor, &dec->index, nibble);
}

static inline __attribute__((always_inline)) void emit_sample(
    volatile uint8_t *audio_ring,
    uint16_t *wp_io,
    uint8_t *prev_io,
    uint8_t cur,
    uint8_t half_rate
) {
    uint16_t wp = *wp_io;
    if (half_rate) {
        audio_ring[wp] = (uint8_t)(((uint16_t)(*prev_io) + (uint16_t)cur) >> 1);
        wp = (wp + 1) & AUDIO_RING_MASK;
    }
    audio_ring[wp] = cur;
    *wp_io = (wp + 1) & AUDIO_RING_MASK;
    *prev_io = cur;
}

void adpcm_avr_decode_from_mem_ex(
    AdpcmDecoderAvr *dec,
    const uint8_t *src,
    uint16_t nbytes,
    uint8_t has_sync,
    uint8_t half_rate,
    volatile uint8_t *audio_ring,
    volatile uint16_t *audio_wpos
) {
    if (nbytes == 0) return;
    int16_t pred = dec->predictor;
    int8_t idx = dec->index;
    uint8_t prev = dec->prev_u8;
    uint16_t pos = 0;
    if (has_sync && nbytes >= 3) {
        pred = (int16_t)((uint16_t)src[0] | ((uint16_t)src[1] << 8));
        idx = (src[2] > 88) ? 88 : (int8_t)src[2];
        pos = 3;
    }
    uint16_t wp = *audio_wpos;
    while (pos < nbytes) {
        uint8_t packed = src[pos++];
        emit_sample(audio_ring, &wp, &prev, decode_nibble_fast(&pred, &idx, packed & 0x0F), half_rate);
        emit_sample(audio_ring, &wp, &prev, decode_nibble_fast(&pred, &idx, packed >> 4), half_rate);
    }
    *audio_wpos = wp;
    dec->predictor = pred;
    dec->index = idx;
    dec->prev_u8 = prev;
}

void adpcm_avr_decode_from_spiram_ex(
    AdpcmDecoderAvr *dec,
    SpiRamRing *ring,
    uint16_t nbytes,
    uint8_t has_sync,
    uint8_t half_rate,
    volatile uint8_t *audio_ring,
    volatile uint16_t *audio_wpos
) {
    if (nbytes == 0) return;

    /* Read compressed ADPCM bytes (<=134 B) in one guarded SPI burst so PA4 is never held during decode */
    uint8_t chunk[160];
    int16_t pred = dec->predictor;
    int8_t idx = dec->index;
    uint8_t prev = dec->prev_u8;
    while (nbytes > 0) {
        uint16_t take = (nbytes > sizeof(chunk)) ? (uint16_t)sizeof(chunk) : nbytes;
        spiram_ring_read(ring, chunk, take);
        nbytes -= take;

        uint16_t pos = 0;
        if (has_sync && take >= 3) {
            pred = (int16_t)((uint16_t)chunk[0] | ((uint16_t)chunk[1] << 8));
            idx = (chunk[2] > 88) ? 88 : (int8_t)chunk[2];
            pos = 3;
            has_sync = 0;
        }

        uint16_t wp = *audio_wpos;
        while (pos < take) {
            uint8_t packed = chunk[pos++];
            emit_sample(audio_ring, &wp, &prev, decode_nibble_fast(&pred, &idx, packed & 0x0F), half_rate);
            emit_sample(audio_ring, &wp, &prev, decode_nibble_fast(&pred, &idx, packed >> 4), half_rate);
        }
        *audio_wpos = wp;
    }
    dec->predictor = pred;
    dec->index = idx;
    dec->prev_u8 = prev;
}
