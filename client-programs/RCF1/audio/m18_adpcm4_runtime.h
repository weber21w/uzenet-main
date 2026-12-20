#pragma once
#include <stdint.h>

#ifndef M18_SFX_VOLUME
#define M18_SFX_VOLUME 192U
#endif

#define M18_SFX_SKID_SHORT 0U
#define M18_SFX_SKID_LONG  1U

void M18AudioInit(void);
void M18AudioStartLoop(void);
void M18AudioStop(void);
uint8_t M18AudioIsPlaying(void);
uint8_t M18AudioTriggerSfx(uint8_t id);
uint8_t M18AudioSfxBusy(void);
void MbAdpcmVsyncService(void);
