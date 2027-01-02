#ifndef QBERT_MODE74_BOARD_RASTER
#define QBERT_MODE74_BOARD_RASTER
#ifdef QBERT_MODE74_COMPACT
#include "CompactGame.h"
#else
#include "../Qbert.h"
#endif
typedef const QbertTileState *(*M74TileLookup)(u8 x,u8 y);
/* Render exactly one 8x8 world-space cell into 32 packed bytes. No framebuffer,
 * mutable board cache, allocation, IRQ change or simulation mutation occurs.
 * Passing a colour map applies a lossless palette permutation at output. */
void Mode74BoardTile(const QbertGame *game,M74TileLookup lookup,s16 world_x,s16 world_y,
                     u8 clear,const u8 *colour_map,u8 out[32]);
/* Shape codes keep the three mutable top colours independent of RGB. */
void Mode74BoardTemplate(const QbertGame *game,M74TileLookup lookup,s16 world_x,s16 world_y,u8 out[32]);
/* Conservative geometry-only empty test: true guarantees all-zero semantic
 * pixels, including every animation phase and palette combination. */
u8 Mode74BoardEmpty(const QbertGame *game,s16 world_x,s16 world_y);
#endif
