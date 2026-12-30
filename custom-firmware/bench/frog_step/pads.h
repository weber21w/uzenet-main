/* Repeatable button presses that reach every move: hops, jumps, wall and
 * double jumps, tongue, stomps, stuns and swimming. */
#ifndef PADS_H
#define PADS_H
static uint16_t pad_rng;
static uint16_t pad_now[2];
static uint8_t pad_hold[2];

static uint16_t pad_random(void)
{
    pad_rng ^= (uint16_t)(pad_rng << 7);
    pad_rng ^= pad_rng >> 9;
    pad_rng ^= (uint16_t)(pad_rng << 8);
    return pad_rng;
}
static void pads_start(uint16_t seed)
{
    pad_rng = seed ? seed : 1;
    pad_now[0] = pad_now[1] = 0;
    pad_hold[0] = pad_hold[1] = 0;
}
static void pads_next(uint16_t pads[2])
{
    uint8_t i;
    for (i = 0; i < 2; i++) {
        if (!pad_hold[i]) {
            uint16_t r = pad_random();
            uint16_t p = (r & 1) ? BTN_LEFT : BTN_RIGHT;
            if (r & 6) p |= BTN_A;                 /* jump, usually */
            if ((r & 0x18) == 0x18) p |= BTN_B;    /* tongue */
            if ((r & 0xE0) == 0xE0) p |= BTN_DOWN; /* stomp */
            if ((r & 0x700) == 0) p = 0;
            pad_now[i] = p;
            pad_hold[i] = (uint8_t)(1 + ((r >> 11) & 31));
        } else
            pad_hold[i]--;
        pads[i] = pad_now[i];
    }
}
#endif
