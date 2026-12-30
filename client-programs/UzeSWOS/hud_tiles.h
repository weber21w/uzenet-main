#ifndef UZESWOS_HUD_TILES_H
#define UZESWOS_HUD_TILES_H
#ifdef UZESWOS_HOST
#include <stdint.h>
typedef uint8_t u8;
#define PROGMEM
#else
#include <uzebox.h>
#include <avr/pgmspace.h>
#endif
#define HUD_TILE_COUNT 41u
extern const u8 hudTiles[HUD_TILE_COUNT*64u] PROGMEM;
#endif
