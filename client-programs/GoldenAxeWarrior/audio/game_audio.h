#ifndef GAW_GAME_AUDIO_H
#define GAW_GAME_AUDIO_H
#include <stdint.h>
void game_audio_init(void);
void game_audio_select(uint8_t command);
void game_audio_scene(uint8_t title,uint8_t room,uint8_t dead);
extern uint8_t music_command;
void game_audio_update(uint8_t events,uint8_t muted);
#endif
