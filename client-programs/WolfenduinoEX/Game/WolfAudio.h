#ifndef WOLF_AUDIO_H
#define WOLF_AUDIO_H
#include "Defines.h"

/* Foreground SPI producer; the scanline mixer consumes only internal SRAM. */
void WolfAudio_init(void);
bool WolfAudio_loadSfx(void);
void WolfAudio_service(void);
void WolfAudio_playSfx(uint8_t id, uint8_t volume, bool enemy);
void WolfAudio_stopSfx(void);
extern volatile uint8_t audio_music_underruns, audio_sfx_underruns[2];
extern uint8_t WolfAudio_error;
#endif
