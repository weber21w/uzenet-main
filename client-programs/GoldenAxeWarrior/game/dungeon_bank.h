#ifndef GAW_DUNGEON_BANK_H
#define GAW_DUNGEON_BANK_H
#include <stdint.h>
/* Native reader for the standalone offline-produced dungeon bank. A renderer
 * supplies this callback from flash/SD/SPI; no Z80 state is consumed at runtime. */
typedef uint8_t (*DungeonRead)(void *context,uint32_t offset);
typedef struct { DungeonRead read;void *context;uint16_t rooms,tiles;uint32_t map_at,bytes; } DungeonBank;
uint8_t dungeon_bank_open(DungeonBank *out,DungeonRead read,void *context,uint32_t bytes);
uint16_t dungeon_bank_tile(const DungeonBank *bank,uint8_t room,uint16_t cell);
uint8_t dungeon_bank_flags(const DungeonBank *bank,uint8_t room,uint16_t cell);
uint8_t dungeon_bank_metatile(const DungeonBank *bank,uint8_t room,uint8_t cell);
#endif
