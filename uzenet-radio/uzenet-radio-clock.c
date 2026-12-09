#include "uzenet-radio-clock.h"

void uzenet_radio_clock_reset(uzenet_radio_clock_t *clock_state)
{
    if(clock_state) clock_state->phase = 0;
}

uint8_t uzenet_radio_clock_step(uzenet_radio_clock_t *clock_state,
                                int correction_ppm)
{
    if(!clock_state) return 0u;
    if(correction_ppm > UZENET_RADIO_CLOCK_MAX_PPM)
        correction_ppm = UZENET_RADIO_CLOCK_MAX_PPM;
    if(correction_ppm < -UZENET_RADIO_CLOCK_MAX_PPM)
        correction_ppm = -UZENET_RADIO_CLOCK_MAX_PPM;

    clock_state->phase += UZENET_RADIO_CLOCK_SCALE + correction_ppm;
    const uint8_t emit = (uint8_t)(clock_state->phase / UZENET_RADIO_CLOCK_SCALE);
    clock_state->phase -= (int32_t)emit * UZENET_RADIO_CLOCK_SCALE;
    return emit;
}
