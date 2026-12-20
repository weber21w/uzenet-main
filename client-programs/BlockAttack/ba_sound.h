#ifndef BA_SOUND_H
#define BA_SOUND_H

#include <uzebox.h>
#include "ba_game.h"

#ifndef BA_ENABLE_SOUND
#define BA_ENABLE_SOUND 0
#endif
#ifndef BA_ENABLE_MUSIC
#define BA_ENABLE_MUSIC 0
#endif

void BA_SoundInit(void);
void BA_SoundResetMatch(void);
void BA_SoundSetMusicTheme(u8 theme);
void BA_SoundSwap(void);
void BA_SoundRaise(void);
void BA_SoundGarbageIncoming(void);
void BA_SoundMenuMove(void);
void BA_SoundMenuConfirm(void);
void BA_SoundMenuBack(void);
void BA_SoundProcessFrame(const BA_Versus *vs, u8 start_overlay, u8 paused, u8 local_player);

#endif
