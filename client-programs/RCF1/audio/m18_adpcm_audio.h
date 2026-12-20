#pragma once
#include <stdint.h>

#define M18_AUDIO_SPI_BASE        0x020000UL
#define M18_AUDIO_REQUIRED_BANKS  64u
#define M18_AUDIO_SFX_SKID_SHORT  0u
#define M18_AUDIO_SFX_SKID_LONG   1u
#define M18_AUDIO_SFX_ENGINE_LOW    2u
#define M18_AUDIO_SFX_ENGINE_MEDIUM 3u
#define M18_AUDIO_SFX_ENGINE_HIGH   4u
#define M18_AUDIO_SFX_LAP           5u
#define M18_AUDIO_SFX_FINISH        6u
#define M18_AUDIO_SFX_COUNTDOWN     7u
#define M18_AUDIO_ENGINE_OFF       0xffu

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
void M18AudioPlayMusic(uint8_t race);
void M18AudioStop(void);
void M18AudioPlayCue(uint8_t id);
#define M18AudioFinishCue() M18AudioPlayCue(M18_AUDIO_SFX_FINISH)
uint8_t M18AudioTriggerSfx(uint8_t id);
uint8_t M18AudioSfxBusy(void);
void M18AudioSetEngineTier(uint8_t tier);
void M18AudioEngineService(void);
void MbAdpcmVsyncService(void);
