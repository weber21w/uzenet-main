#ifndef GAW_AUDIO_OUTPUT_H
#define GAW_AUDIO_OUTPUT_H
#include "sms_psg.h"
extern volatile uint16_t sms_phase[3], sms_step[3], sms_noise_phase, sms_noise_step, sms_lfsr;
extern volatile uint8_t sms_amp[3], sms_noise_amp, sms_white, sms_last, sms_out_of_range;
void sms_audio_write(SmsPsg *psg, uint8_t value);
/* Prepare a complete frame's driver writes for the next VSYNC. */
void sms_audio_commit(const SmsPsg *psg);
#endif
