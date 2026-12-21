#ifndef GAW_ASSET_STORE_H
#define GAW_ASSET_STORE_H
#include <stdint.h>
extern uint8_t asset_status;
/* Returns true only after a complete CRC-verified room is resident. */
uint8_t game_asset_room(uint8_t room);
uint8_t game_asset_map(uint16_t position);
uint8_t game_asset_meta(uint16_t position);
void game_asset_copy_meta(uint16_t position,void *out,uint8_t bytes);
/* Startup/Continue rooms have no enemies. No SPI access before readiness. */
uint8_t game_asset_spawns_ready(void);
uint8_t game_asset_solid(uint8_t room,uint8_t x,uint8_t y);
void game_asset_sprite(uint16_t pattern,uint8_t *out);
#endif
