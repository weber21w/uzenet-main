#ifndef MEGALEMMINGS_AUDIO_H
#define MEGALEMMINGS_AUDIO_H

#ifdef MEGALEMMINGS_HOST
#include <stdint.h>
typedef uint8_t u8;
typedef uint16_t u16;
#else
#include <uzebox.h>
#endif

enum {
    AUDIO_MODE_BOTH=0,
    AUDIO_MODE_SFX,
    AUDIO_MODE_OFF,
    AUDIO_MODE_COUNT
};

enum {
    AUDIO_SCENE_MENU=0,
    AUDIO_SCENE_GAME,
    AUDIO_SCENE_RESULT
};

enum {
    AUDIO_SFX_UI_MOVE=0,
    AUDIO_SFX_UI_CONFIRM,
    AUDIO_SFX_UI_BACK,
    AUDIO_SFX_SKILL_SELECT,
    AUDIO_SFX_SKILL_ASSIGN,
    AUDIO_SFX_SAVE,
    AUDIO_SFX_EXPLOSION,
    AUDIO_SFX_DROWN,
    AUDIO_SFX_BURN,
    AUDIO_SFX_WIN,
    AUDIO_SFX_FAIL,
    AUDIO_SFX_PAUSE,
    AUDIO_SFX_COUNT
};

void Audio_Init(void);
void Audio_SetScene(u8 scene,u8 variant);
void Audio_FrameStart(void);
/* Called only while the main loop owns SD/SPI during a level load. */
u8 Audio_PreloadPendingSong(void);
void Audio_StopMusic(void);
void Audio_Play(u8 sfx);
u8 Audio_Mode(void);
void Audio_SetMode(u8 mode);
void Audio_CycleMode(void);

#ifdef MEGALEMMINGS_HOST
void Audio_HostResetStats(void);
u16 Audio_HostSfxCount(u8 sfx);
u8 Audio_HostScene(void);
u8 Audio_HostVariant(void);
#endif

#endif
