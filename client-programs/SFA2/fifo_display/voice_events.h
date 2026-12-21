#ifndef SFA2_VOICE_EVENTS_H
#define SFA2_VOICE_EVENTS_H
#include <stdint.h>
/* Order matches the generated AUDIO_VOICE_CLIPS lookup. */
#include "voice_event_ids.h"
extern uint8_t game_voice[2],game_meter_event;
/* Consecutive IDs match the permanent misc sample directory. Zero is silent. */
extern uint8_t game_sfx[2],game_meter_flash[2],game_super_ko;
static inline uint8_t VoicePriority(uint8_t voice){
    return voice==VOICE_DEFEAT?3:voice>=VOICE_HIT1&&voice<=VOICE_HIT3?2:1;
}
#endif
