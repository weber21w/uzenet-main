#pragma once
#include <uzebox.h>
#include "nes_music.h"
#define SFX_TELEPORT 0x23
#define SFX_SHOT_HIT 0x17
enum {SFX_EQUIPMENT=0x11,SFX_STUN=0x24,SFX_LETTER=0x25,SFX_LEVELUP=0x10,SFX_DEATH=0x2f,SFX_SHOT=0x18,SFX_TREASURE=0x16,SFX_KEY=0x1a,SFX_HIT=0x1b,SFX_DOOR=0x1c,SFX_FOOD=0x34,SFX_EXIT=0x22,SFX_POTION=0x0f,SFX_BOMB=0x15};
void GameAudioStart(void);
void GameAudioTick(u8 paused);
void GameSound(u8 id);
void GameHurtVoice(u16 health);
extern volatile u8 game_sfx;
extern volatile u16 game_music_frames;
extern u8 game_music_track;
