#ifndef AMOEBAX_SOUND_H
#define AMOEBAX_SOUND_H

#include <uzebox.h>
#include "amoebax_game.h"

#ifndef AX_ENABLE_SOUND
#define AX_ENABLE_SOUND 0
#endif

void AX_SoundInit(void);
void AX_SoundTitle(void);
void AX_SoundRound(u8 round);
void AX_SoundResetMatch(AX_Match *m);
void AX_SoundProcessFrame(AX_Match *m);
void AX_SoundMenuMove(void);
void AX_SoundPause(void);

#endif
