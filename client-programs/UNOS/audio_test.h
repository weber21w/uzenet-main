#pragma once
#include <stdint.h>
#include <defines.h>

#define UOS_AUDIO_SPI_BANK        0u
#define UOS_AUDIO_SPI_ADDR        0x4000u
#define UOS_AUDIO_SOURCE_BYTES    256u
#define UOS_AUDIO_SEED_BYTES      32u
#define UOS_AUDIO_SAMPLES_CYCLE   64u
#define UOS_AUDIO_VOLUME          192u
#define UOS_AUDIO_BANK_SAMPLES    SYNC_HSYNC_PULSES
#define UOS_AUDIO_BUFFER_SAMPLES  (UOS_AUDIO_BANK_SAMPLES*2u)

void UosAudioInstallTestTone(void);
void UosAudioInit(void);
void UosAudioService(void);
