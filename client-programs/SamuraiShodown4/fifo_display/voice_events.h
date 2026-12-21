#ifndef SFA2_VOICE_EVENTS_H
#define SFA2_VOICE_EVENTS_H
#include <stdint.h>
/* Order matches the generated AUDIO_VOICE_CLIPS lookup. */
enum {VOICE_FIREBALL,VOICE_UPPERCUT,VOICE_TATSU,VOICE_DEFEAT,
      VOICE_HIT1,VOICE_HIT2,VOICE_HIT3,VOICE_THROW_ESCAPE,
      VOICE_SUPER,VOICE_SELECTION,VOICE_INTRO,VOICE_VICTORY,VOICE_VICTORY2,VOICE_TAUNT,VOICE_THROW,VOICE_CRUSHER,VOICE_RAGING,VOICE_TELEPORT,VOICE_COUNT,VOICE_NONE=255};
extern uint8_t game_voice[2],game_meter_event;
/* Consecutive IDs match the permanent misc sample directory. Zero is silent. */
enum {SFX_NONE,SFX_HIT_LIGHT,SFX_HIT_MED,SFX_HIT_HARD,SFX_HIT_HARD2,
      SFX_BLOCK_LIGHT,SFX_BLOCK_MED,SFX_BLOCK_HARD,SFX_DIZZY,
      SFX_SUPER_CHARGE,SFX_SUPER_KO,SFX_LAND};
extern uint8_t game_sfx[2],game_meter_flash[2],game_super_ko;
static inline uint8_t VoicePriority(uint8_t voice){
    return voice==VOICE_DEFEAT?3:voice>=VOICE_HIT1&&voice<=VOICE_HIT3?2:1;
}
#endif
