#ifndef WOLFMUSIC_H_
#define WOLFMUSIC_H_

#include "Defines.h"

void WolfMusic_init(void);
bool WolfMusic_loadSongToSpi(uint8_t song);
void WolfMusic_startSong(uint8_t song);
void WolfMusic_stopSong(void);
void WolfMusic_stopAllPlayback(void);
void WolfMusic_waitVsync(uint8_t frames);
void WolfMusic_waitFramePaced(uint16_t started, uint8_t targetFrames);
void WolfMusic_serviceFrame(void);

#endif
