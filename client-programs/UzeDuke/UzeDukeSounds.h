#ifndef UZEDUKE_SOUNDS_H
#define UZEDUKE_SOUNDS_H

#include <stdint.h>

#ifndef DOOM_ENABLE_SFX
#define DOOM_ENABLE_SFX 1
#endif

enum {
    DOOM_SFX_SSG=0,
    DOOM_SFX_CHAINGUN,
    DOOM_SFX_ROCKET,
    DOOM_SFX_EXPLODE,
    DOOM_SFX_PLASMA,
    DOOM_SFX_PLASMA_HIT,
    DOOM_SFX_PICKUP,
    DOOM_SFX_MOVER,
    DOOM_SFX_HURT,
    DOOM_SFX_DEATH,
    DOOM_SFX_UI,
    DOOM_SFX_JET,
    DOOM_SFX_DRY,
    DOOM_SFX_COUNT
};

#if DOOM_ENABLE_SFX
void DoomSound_Init(void);
void DoomSound_Play(uint8_t id,uint8_t volume);
#else
#define DoomSound_Init() ((void)0)
#define DoomSound_Play(id,volume) ((void)(id),(void)(volume))
#endif

#endif
