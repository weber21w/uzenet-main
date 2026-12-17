#pragma once
#include <stdint.h>
void MmAudioStart(uint8_t song);
void MmAudioStop(void);
void MmAudioFrame(void);
void MmAudioEffect(uint8_t channel,uint8_t effect);
