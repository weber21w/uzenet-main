#ifndef SOUNDS_H
#define SOUNDS_H

#include "Defines.h"

typedef enum SoundId
{
	SFX_ATTACK = 0,
	SFX_KILL,
	SFX_HIT,
	SFX_PLAYER_DEATH,
	SFX_SPOT_PLAYER,
	SFX_SHOOT,
	SFX_PICKUP,
	SFX_OUCH,
	SFX_COUNT
}SoundId;

#define Sounds_Attack		((uint8_t)SFX_ATTACK)
#define Sounds_Kill		((uint8_t)SFX_KILL)
#define Sounds_Hit		((uint8_t)SFX_HIT)
#define Sounds_PlayerDeath	((uint8_t)SFX_PLAYER_DEATH)
#define Sounds_SpotPlayer	((uint8_t)SFX_SPOT_PLAYER)
#define Sounds_Shoot		((uint8_t)SFX_SHOOT)
#define Sounds_Pickup		((uint8_t)SFX_PICKUP)
#define Sounds_Ouch		((uint8_t)SFX_OUCH)

#define SOUNDS_SONG_NONE 0
#define SOUNDS_SONG_GAME 1

extern const struct PatchStruct Sounds_Patches[] PROGMEM;

void Sound_Play(uint8_t soundId);
void Sound_PlayAt(uint8_t soundId, int16_t x, int16_t y);
void Sound_PlayEnemyAt(uint8_t soundId, int16_t x, int16_t y);
bool Sound_IsEnabled(void);
void Sound_SetEnabled(bool isEnabled);
bool Sound_IsSfxEnabled(void);
bool Sound_IsMusicEnabled(void);
void Sound_SetSfxEnabled(bool isEnabled);
void Sound_SetMusicEnabled(bool isEnabled);

void Sounds_Init(void);
void Sounds_StartTitleSong(void);
void Sounds_StartGameSong(void);
void Sounds_SetSong(uint8_t songId);
void Sounds_OnAudioEnabledChanged(bool isEnabled);

#if EXTERNAL_MUSIC
typedef enum SoundsExternalLoadResult
{
	SOUNDS_EXTERNAL_OK = 0,
	SOUNDS_EXTERNAL_SD_INIT,
	SOUNDS_EXTERNAL_FILE_NOT_FOUND,
	SOUNDS_EXTERNAL_DIRECTORY_READ,
	SOUNDS_EXTERNAL_DAT_HEADER,
	SOUNDS_EXTERNAL_SEEK,
	SOUNDS_EXTERNAL_SPI_RAM,
	SOUNDS_EXTERNAL_DATA_READ
}SoundsExternalLoadResult;

uint8_t Sounds_LoadExternalMusic(void);
uint8_t Sounds_GetExternalLoadDetail(void);
uint8_t Sounds_GetExternalFsType(void);
void Sounds_PumpStream(void);
#else
// Standard builds have no external stream feeder. Keep the frame-wait call
// site common to both variants without emitting a function call or symbol.
#define Sounds_PumpStream() ((void)0)
#endif

#endif
