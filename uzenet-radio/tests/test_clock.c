#include "../uzenet-radio-clock.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static uint64_t run(unsigned inputs, int ppm)
{
    uzenet_radio_clock_t clock_state;
    uzenet_radio_clock_reset(&clock_state);
    uint64_t emitted = 0u;
    for(unsigned i = 0u; i < inputs; ++i){
        const uint8_t n = uzenet_radio_clock_step(&clock_state, ppm);
        assert(n <= 2u);
        emitted += n;
    }
    assert(clock_state.phase >= 0);
    assert(clock_state.phase < UZENET_RADIO_CLOCK_SCALE);
    return emitted;
}

int main(void)
{
    assert(run(200000u, 0) == 200000u);
    assert(run(200000u, 5000) == 201000u);
    assert(run(200000u, -5000) == 199000u);
    assert(run(200000u, 500000) == 201000u);   /* positive clamp */
    assert(run(200000u, -500000) == 199000u); /* negative clamp */

    /* At +5000 ppm, no local correction burst can exceed two samples. */
    uzenet_radio_clock_t clock_state;
    uzenet_radio_clock_reset(&clock_state);
    unsigned doubles = 0u;
    for(unsigned i = 0u; i < 1000u; ++i)
        if(uzenet_radio_clock_step(&clock_state, 5000) == 2u) ++doubles;
    assert(doubles == 5u);

    puts("PASS: bounded server clock correction sample counts");
    return 0;
}
