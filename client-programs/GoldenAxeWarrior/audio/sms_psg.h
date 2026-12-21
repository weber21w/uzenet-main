#ifndef GAW_SMS_PSG_H
#define GAW_SMS_PSG_H
#include <stdint.h>

/* Sega PSG only. Register writes and synthesis belong to the foreground. */
typedef struct {
    uint16_t period[3];
    int16_t remaining[3], noise_remaining;
    uint16_t lfsr;
    uint8_t level[3], attenuation[4], noise, latch, fraction;
} SmsPsg;

void sms_psg_reset(SmsPsg *psg);
void sms_psg_write(SmsPsg *psg, uint8_t value);
/* One sample per 1820 AVR clocks, SMS clock = AVR clock / 8. */
uint8_t sms_psg_sample(SmsPsg *psg);
#endif
