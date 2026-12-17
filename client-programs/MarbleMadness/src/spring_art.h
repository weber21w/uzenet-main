#pragma once
#include <stdint.h>

/* Original frame95's dynamic sprite cells, derived from a retained packed
   phase snapshot. This decoder is not yet connected to the campaign renderer.
   Output is36 native CHR tile numbers in native draw order;255 is empty.
   phases[18] and tiles[36] must not overlap. Invalid arguments change nothing. */
uint8_t MmSpringArtTiles(const uint8_t *phases,uint8_t channel,uint8_t *tiles);

/* Native OAM cell origins. X is absolute and Y wraps independently; actor X
   and flags do not participate. Palette1 and viewport conversion are caller
   responsibilities. Return0 without changing outputs for invalid arguments. */
uint8_t MmSpringArtCell(uint8_t channel,uint8_t cell,uint8_t actor_y,
                        uint8_t *x,uint8_t *y);
