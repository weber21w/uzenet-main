#ifndef UZENET_RADIO_CLOCK_H
#define UZENET_RADIO_CLOCK_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define UZENET_RADIO_CLOCK_SCALE   1000000L
#define UZENET_RADIO_CLOCK_MAX_PPM 5000

typedef struct {
    int32_t phase;
} uzenet_radio_clock_t;

void uzenet_radio_clock_reset(uzenet_radio_clock_t *clock_state);

/*
 * Advance one source sample and return the number of corrected output samples
 * to emit (0, 1, or 2). Positive ppm fills the client faster; negative ppm
 * drains it. The request is clamped to +/-5000 ppm.
 */
uint8_t uzenet_radio_clock_step(uzenet_radio_clock_t *clock_state,
                                int correction_ppm);

#ifdef __cplusplus
}
#endif

#endif
