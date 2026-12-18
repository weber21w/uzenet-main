#pragma once
#include <stdint.h>

#ifndef M18_AUDIO_SPI_BANK
#define M18_AUDIO_SPI_BANK 2U
#endif
#ifndef M18_SPI_RAM_BANKS_REQUIRED
#define M18_SPI_RAM_BANKS_REQUIRED 64U
#endif
#define M18_AUDIO_SPI_BASE ((uint32_t)M18_AUDIO_SPI_BANK<<16)
#define M18_AUDIO_REQUIRED_BANKS M18_SPI_RAM_BANKS_REQUIRED
#define M18_AUDIO_UZE_RECORD_SECTORS 121U

#define M18_AUDIO_LOAD_OK      0U
#define M18_AUDIO_LOAD_FS      1U
#define M18_AUDIO_LOAD_SPI     2U
#define M18_AUDIO_LOAD_FILE    3U
#define M18_AUDIO_LOAD_READ    4U
#define M18_AUDIO_LOAD_VERIFY  5U
#define M18_AUDIO_LOAD_BUSY    0xffU

uint8_t M18AudioLoadBegin(void);
uint8_t M18AudioLoadStep(void);
uint8_t M18AudioLoadFromSelf(void);
