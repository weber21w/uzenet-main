#include "uzenet-radio-dsp.h"
#include "uzenet-radio-settings.h"

#include <string.h>

void uzenet_radio_dsp_reset(uzenet_radio_dsp_t *state)
{
    if(!state) return;
    memset(state, 0, sizeof(*state));
    state->normalizer_gain = 1.0;
}

int16_t uzenet_radio_dsp_process(uzenet_radio_dsp_t *state, int16_t input,
                                 uint8_t volume_percent, uint8_t tone,
                                 uint8_t normalize)
{
    if(!state) return input;
    if(volume_percent > UZENET_RADIO_VOLUME_MAX)
        volume_percent = UZENET_RADIO_VOLUME_MAX;
    if(tone >= UZENET_RADIO_TONE_COUNT) tone = UZENET_RADIO_TONE_FLAT;

    double x = (double)input;
    double dc = x - state->previous_input + 0.995 * state->previous_output;
    state->previous_input = x;
    state->previous_output = dc;

    state->lowpass += (dc - state->lowpass) * 0.125;
    double shaped = dc;
    if(tone == UZENET_RADIO_TONE_WARM)
        shaped = dc * 0.72 + state->lowpass * 0.28;
    else if(tone == UZENET_RADIO_TONE_BRIGHT)
        shaped = dc + (dc - state->lowpass) * 0.20;

    double magnitude = shaped < 0.0 ? -shaped : shaped;
    const double env_rate = magnitude > state->envelope ? 0.008 : 0.00035;
    state->envelope += (magnitude - state->envelope) * env_rate;

    double desired = 1.0;
    if(normalize){
        desired = 7800.0 / (state->envelope + 400.0);
        if(desired < 0.62) desired = 0.62;
        if(desired > 1.75) desired = 1.75;
    }
    const double gain_rate = desired < state->normalizer_gain ? 0.0015 : 0.00025;
    state->normalizer_gain += (desired - state->normalizer_gain) * gain_rate;
    shaped *= state->normalizer_gain * (double)volume_percent / 100.0;

    double absolute = shaped < 0.0 ? -shaped : shaped;
    if(absolute > 28000.0){
        absolute = 28000.0 + (absolute - 28000.0) * 0.16;
        if(absolute > 32767.0) absolute = 32767.0;
        shaped = shaped < 0.0 ? -absolute : absolute;
    }
    if(shaped > 32767.0) shaped = 32767.0;
    if(shaped < -32768.0) shaped = -32768.0;
    return (int16_t)shaped;
}
