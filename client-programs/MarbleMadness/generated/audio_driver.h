#pragma once
#include <stdint.h>
void AudioDriverStart(uint8_t song);
void AudioDriverTick(void);
void AudioDriverSound(uint8_t channel,uint8_t effect);
void AudioDriverMuteMusic(void);
extern uint8_t driver_fault;
