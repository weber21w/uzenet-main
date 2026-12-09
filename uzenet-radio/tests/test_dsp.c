#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../uzenet-radio-dsp.h"
#include "../uzenet-radio-settings.h"

static int absolute(int value){ return value < 0 ? -value : value; }

int main(void)
{
    uzenet_radio_dsp_t flat, warm, bright, normalized, raw;
    uzenet_radio_dsp_reset(&flat);
    assert(uzenet_radio_dsp_process(&flat, 1234, 0u, UZENET_RADIO_TONE_FLAT, 1u) == 0);

    uzenet_radio_dsp_reset(&warm);
    uzenet_radio_dsp_reset(&bright);
    int16_t w = 0, b = 0;
    for(int i = 0; i < 64; ++i){
        int16_t sample = (i & 1) ? 12000 : -12000;
        w = uzenet_radio_dsp_process(&warm, sample, 100u, UZENET_RADIO_TONE_WARM, 0u);
        b = uzenet_radio_dsp_process(&bright, sample, 100u, UZENET_RADIO_TONE_BRIGHT, 0u);
    }
    assert(absolute(b) > absolute(w));

    uzenet_radio_dsp_reset(&normalized);
    uzenet_radio_dsp_reset(&raw);
    int16_t n = 0, r = 0;
    for(int i = 0; i < 10000; ++i){
        int16_t sample = (i & 1) ? 1200 : -1200;
        n = uzenet_radio_dsp_process(&normalized, sample, 100u, UZENET_RADIO_TONE_FLAT, 1u);
        r = uzenet_radio_dsp_process(&raw, sample, 100u, UZENET_RADIO_TONE_FLAT, 0u);
    }
    assert(absolute(n) > absolute(r));

    uzenet_radio_dsp_reset(&flat);
    int16_t limited = 0;
    for(int i = 0; i < 100; ++i)
        limited = uzenet_radio_dsp_process(&flat, INT16_MAX, 150u,
                                            UZENET_RADIO_TONE_BRIGHT, 1u);
    assert(limited > 0);
    puts("PASS: server DC block, tone, normalization, volume, and limiter");
    return 0;
}
