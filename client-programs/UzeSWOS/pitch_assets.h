#ifndef UZESWOS_PITCH_ASSETS_H
#define UZESWOS_PITCH_ASSETS_H
#ifdef UZESWOS_HOST
#include <stdint.h>
typedef uint8_t u8;
#define PROGMEM
#else
#include <uzebox.h>
#include <avr/pgmspace.h>
#endif
#define SWOS_PITCH_TILE_COUNT 215u
#define SWOS_PITCH_TILE_BYTES 18u
extern const u8 swosPitchMap[42u*55u] PROGMEM;
extern const u8 swosPitchTiles[SWOS_PITCH_TILE_COUNT*SWOS_PITCH_TILE_BYTES] PROGMEM;
#endif
