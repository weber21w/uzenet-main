#pragma once
#include <stdint.h>

#define M18_AUDIO_SPI_BASE       0x020000UL
#define M18_AUDIO_REQUIRED_BANKS 64u
#define M18_AUDIO_SFX_SKID_SHORT 0u
#define M18_AUDIO_SFX_SKID_LONG  1u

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

void M18AudioPrepare(void);
void M18AudioStart(void);
void M18AudioStop(void);
uint8_t M18AudioTriggerSfx(uint8_t id);
uint8_t M18AudioSfxBusy(void);

/* Called from the stock VSYNC mixer. update_sound itself is unchanged. */
void M18AudioVsyncService(void);
