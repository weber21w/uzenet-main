#ifndef GAW_SAVE_H
#define GAW_SAVE_H
#include "core.h"
#define GAME_SAVE_BYTES 60
#define GAME_SAVE_VERSION 21
#define GAME_SAVE_FLAGS_AT 13
#define GAME_SAVE_CRC_AT 58
#define GAME_SAVE_FLAG_BITS ((GAME_SAVE_CRC_AT-GAME_SAVE_FLAGS_AT)*8)
#ifdef __AVR__
uint8_t game_save_read(uint8_t data[GAME_SAVE_BYTES]);
uint8_t game_save_write(const uint8_t data[GAME_SAVE_BYTES]);
#endif
void game_save_pack(const Game *g,uint8_t data[GAME_SAVE_BYTES]);
/* retain is for a freshly reset co-op retry: merge live shared facts with
 * the checkpoint while restoring personal stats/items from it. */
uint8_t game_save_restore(Game *g,const uint8_t data[GAME_SAVE_BYTES],uint8_t retain);
#define game_save_unpack(g,data) game_save_restore(g,data,0)
uint8_t game_save_valid(const uint8_t data[GAME_SAVE_BYTES]);
#endif
