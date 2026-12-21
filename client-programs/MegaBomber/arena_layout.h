#ifndef MEGABOMBER_ARENA_LAYOUT_H
#define MEGABOMBER_ARENA_LAYOUT_H

/* Arena geometry is needed by generated/static map data before engine.h pulls
   in the rest of the gameplay definitions.  Keep these layout-only constants
   independent of Uzebox/kernel types so map includes can use them safely. */
#define ARENA_START_X 0
#define ARENA_START_Y 0
#define ARENA_W 15
#define ARENA_H 11
#define ARENA_END_X (ARENA_START_X+((ARENA_W-1)*2))
#define ARENA_END_Y (ARENA_START_Y+((ARENA_H-1)*2))
#define ARENA_CELLS (ARENA_W*ARENA_H)
#define ARENA_PACKED_BYTES ((ARENA_CELLS+3)/4)
#define ARENA_BIT_BYTES ((ARENA_CELLS+7)/8)

#endif
