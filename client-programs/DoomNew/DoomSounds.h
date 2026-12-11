#ifndef DOOM_SOUNDS_H
#define DOOM_SOUNDS_H

#include <stdint.h>

#ifndef DOOM_ENABLE_SFX
#define DOOM_ENABLE_SFX 1
#endif
#ifndef DOOM_ENABLE_MUSIC
#define DOOM_ENABLE_MUSIC 0
#endif

enum {
    DOOM_SFX_SSG=0,
    DOOM_SFX_SSG_OPEN,
    DOOM_SFX_SSG_LOAD,
    DOOM_SFX_SSG_CLOSE,
    DOOM_SFX_CHAINGUN,
    DOOM_SFX_ROCKET,
    DOOM_SFX_EXPLODE,
    DOOM_SFX_PLASMA,
    DOOM_SFX_PLASMA_HIT,
    DOOM_SFX_PICKUP,
    DOOM_SFX_MOVER,
    DOOM_SFX_HURT,
    DOOM_SFX_DEATH,
    DOOM_SFX_COUNT
};
#if DOOM_ADPCM4
#define DOOM_SFX_DOOR_CLOSE 13u
#define DOOM_SFX_TELEPORT 14u
#define DOOM_SFX_DEATH2 15u
#define DOOM_SFX_WEAPON_PICKUP 16u
#define DOOM_SFX_SWITCH_ON 17u
#define DOOM_SFX_SWITCH_OFF 18u
#define DOOM_SFX_PLATFORM_START 19u
#define DOOM_SFX_PLATFORM_STOP 20u
#define DOOM_SFX_UMF 21u
#define DOOM_SFX_JUMP 22u
#else
#define DOOM_SFX_WEAPON_PICKUP DOOM_SFX_SSG_CLOSE
#define DOOM_SFX_SWITCH_ON DOOM_SFX_MOVER
#endif

#if DOOM_ENABLE_SFX || DOOM_ENABLE_MUSIC
void DoomSound_Init(void);
#else
#define DoomSound_Init() ((void)0)
#endif

#if DOOM_ENABLE_SFX
void DoomSound_Play(uint8_t id,uint8_t volume);
#else
#define DoomSound_Play(id,volume) ((void)(id),(void)(volume))
#endif

#if DOOM_ADPCM4
void DoomSound_Stop(void);
#endif

#if DOOM_ENABLE_MUSIC
void DoomSound_LevelLoaded(void);
void DoomSound_Pump(void);
#else
#define DoomSound_LevelLoaded() ((void)0)
#define DoomSound_Pump() ((void)0)
#endif

#endif
