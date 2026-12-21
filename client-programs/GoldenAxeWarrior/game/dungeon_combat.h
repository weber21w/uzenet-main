#ifndef GAW_DUNGEON_COMBAT_H
#define GAW_DUNGEON_COMBAT_H
#include "core.h"
enum { DUNGEON_KEY_229=1,DUNGEON_KEY_197=2,DUNGEON_KEY_147=4,DUNGEON_GATE_164=8,DUNGEON_BRIDGE_181=16,DUNGEON_QUEST_MASK=31 };
/* Quarter-pixel steering phase is carried in the upper state nibble, so a
 * battle snapshot can preserve it without another resident actor array. */
void dungeon_guard_update(Game *g,uint8_t slot);
void dungeon_bat_update(Game *g,uint8_t slot);
void dungeon_bizarrian_update(Game *g,uint8_t slot);
uint8_t dungeon_key_receipt(uint8_t room);
void dungeon_room_update(Game *g);
void dungeon_merge_quests(Game *g,uint16_t incoming);
void dungeon_geometry_sync(const Game *g);
int8_t dungeon_collision(uint8_t room,int16_t x,int16_t y);
uint8_t dungeon_map_tile(const Game *g,uint16_t position,uint8_t original);
#endif
