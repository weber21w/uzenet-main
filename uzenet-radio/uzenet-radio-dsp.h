#ifndef UZENET_RADIO_DSP_H
#define UZENET_RADIO_DSP_H

#include <stdint.h>

typedef struct {
    double previous_input;
    double previous_output;
    double lowpass;
    double envelope;
    double normalizer_gain;
} uzenet_radio_dsp_t;

void uzenet_radio_dsp_reset(uzenet_radio_dsp_t *state);
int16_t uzenet_radio_dsp_process(uzenet_radio_dsp_t *state, int16_t input,
                                 uint8_t volume_percent, uint8_t tone,
                                 uint8_t normalize);

#endif
