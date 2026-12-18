#pragma once
#include <stdint.h>

#define M18_AUDIO_SPI_BASE       0x020000UL
#define M18_AUDIO_REQUIRED_BANKS 64u

#define M18_STAGE_SFX_SHORT 0u
#define M18_STAGE_SFX_LONG  1u

#define M18_AUDIO_LOAD_OK      0u
#define M18_AUDIO_LOAD_FS      1u
#define M18_AUDIO_LOAD_SPI     2u
#define M18_AUDIO_LOAD_FILE    3u
#define M18_AUDIO_LOAD_READ    4u
#define M18_AUDIO_LOAD_VERIFY  5u
#define M18_AUDIO_LOAD_BUSY    0xffu

uint8_t M18AudioLoadBegin(void);
uint8_t M18AudioLoadStep(void);
uint8_t M18AudioLoadFromSelf(void);

void M18StageAudioInit(void);
void M18StageAudioPrepare(void);
void M18StageAudioStart(void);
void M18StageAudioStop(void);
uint8_t M18StageAudioTriggerSfx(uint8_t id);
uint8_t M18StageAudioSfxBusy(void);
void M18StageAudioVsyncService(void);
