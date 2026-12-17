#pragma once
#include <stdint.h>
#ifdef MM_AUDIO_GAME_HOOKS
void MmAudioEffect(uint8_t channel,uint8_t effect);
#define MM_SOUND(c,e) MmAudioEffect(c,e)
#else
#define MM_SOUND(c,e) ((void)0)
#endif
