#ifndef JOUST_TEXT_H
#define JOUST_TEXT_H
#include "joust7800_types.h"

/* Native Mode 13: draw one row from a RAM string, bounded by max_chars and
 * the right edge. Call after ProcessSprites, during the composition window.
 * Printable ASCII 32..126 is supported; other bytes draw '?'. Returns the
 * number of characters drawn, stopping before RAM tile capacity is exceeded.
 * White capitals/spaces reuse flash tiles. Other distinct characters consume
 * one free RAM tile each; repeats within this call reuse their generated tile.
 * No permanent tile reservation, fixed SRAM cache, or name buffer is needed.
 * Names are opaque white-on-black cells and are redrawn on each composition.
 */
u8 JoustNative_DrawText(u8 x,u8 y,const char *name,u8 max_chars);
#endif
