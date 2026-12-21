#include "sms_psg.h"
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#define TABLE PROGMEM
#define READ(p) pgm_read_byte(p)
#else
#define TABLE
#define READ(p) (*(p))
#endif

/* 2 dB attenuation, rounded to keep four bipolar voices inside 8-bit PWM. */
static const uint8_t gain[16] TABLE =
    {31,25,20,16,12,10,8,6,5,4,3,2,2,2,1,0};

void sms_psg_reset(SmsPsg *p) {
    uint8_t i;
    memset(p, 0, sizeof(*p));
    p->lfsr = 0x8000;
    p->noise_remaining = 32;
    for (i = 0; i < 4; ++i) p->attenuation[i] = 15;
    for (i = 0; i < 3; ++i) p->remaining[i] = 1;
}

void sms_psg_write(SmsPsg *p, uint8_t value) {
    uint8_t channel;
    if (value & 0x80) p->latch = (value >> 4) & 7;
    channel = p->latch >> 1;
    if (p->latch & 1) {
        p->attenuation[channel] = value & 15;
    } else if (channel == 3) {
        p->noise = value & 7;
        /* Every noise-register write resets the shift register, even if
         * the value is unchanged. The divider phase is preserved. */
        p->lfsr = 0x8000;
    } else if (value & 0x80) {
        p->period[channel] = (p->period[channel] & 0x3f0) | (value & 15);
    } else {
        p->period[channel] = (p->period[channel] & 15) | ((uint16_t)(value & 63) << 4);
    }
}

static void noise_clock(SmsPsg *p) {
    uint8_t feedback = p->lfsr & 1;
    if (p->noise & 4) feedback ^= (p->lfsr >> 3) & 1;
    p->lfsr = (p->lfsr >> 1) | ((uint16_t)feedback << 15);
}

uint8_t sms_psg_sample(SmsPsg *p) {
    uint8_t i, ticks, amplitude;
    int16_t mix = 128;
    /* 1820 / (8 * 16) = 455/32 PSG divider ticks per sample. */
    uint16_t elapsed = p->fraction + 455;
    p->fraction = elapsed & 31;
    ticks = elapsed >> 5;
    for (i = 0; i < 3; ++i) {
        uint16_t reload = p->period[i] ? p->period[i] : 1;
        p->remaining[i] -= ticks;
        while (p->remaining[i] <= 0) {
            p->remaining[i] += reload;
            p->level[i] ^= 1;
            if (i == 2 && (p->noise & 3) == 3 && p->level[i]) noise_clock(p);
        }
        amplitude = READ(gain + p->attenuation[i]);
        mix += (p->period[i] <= 1 || p->level[i]) ? amplitude : -(int16_t)amplitude;
    }
    if ((p->noise & 3) != 3) {
        p->noise_remaining -= ticks;
        while (p->noise_remaining <= 0) {
            p->noise_remaining += (uint16_t)32 << (p->noise & 3);
            noise_clock(p);
        }
    }
    amplitude = READ(gain + p->attenuation[3]);
    mix += (p->lfsr & 1) ? amplitude : -(int16_t)amplitude;
    return (uint8_t)mix;
}
