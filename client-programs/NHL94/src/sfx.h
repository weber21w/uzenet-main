#pragma once
#include <stdint.h>
#define NHL_SFX_UI_MOVE 16
#define NHL_SFX_UI_OK   17
#define NHL_SFX_ORGAN   18
extern volatile uint8_t nhl_audio_on;
void NhlSfxQueue(uint8_t cue);
void NhlSfxTick(void);
void NhlSfxSilence(void);
