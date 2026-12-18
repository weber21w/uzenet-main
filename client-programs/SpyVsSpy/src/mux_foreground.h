#pragma once
#include "ppu_config.h"
/* Cold preparation snapshot, disjoint from PPU inputs and the future MUXR
 * destination at $18000. No complete BG plane is retained here. All source
 * sprites survive losslessly; the bound is 64 records * 16 rows * two cells.
 * This is SPI presentation scratch, never executable code or an SD file.
 */
#define SPY_MUX_FG_BASE 0x15924
#define SPY_MUX_FG_HEADER 0
#define SPY_MUX_FG_OFFSETS 64
#define SPY_MUX_FG_PALETTES (SPY_MUX_FG_OFFSETS+241*2)
#define SPY_MUX_FG_MASKS (SPY_MUX_FG_PALETTES+60)
#define SPY_MUX_FG_PIXELS (SPY_MUX_FG_MASKS+240*4)
#define SPY_MUX_FG_MAX_PIXELS (64*16*2*4)
#define SPY_MUX_FG_BYTES (SPY_MUX_FG_PIXELS+SPY_MUX_FG_MAX_PIXELS)
#if SPY_MUX_FG_BASE < SPY_PPU_REGISTERS+4
#error Foreground snapshot overlaps canonical PPU input
#endif
#if SPY_MUX_FG_BASE+SPY_MUX_FG_BYTES > 0x18000
#error Foreground snapshot overlaps MUXR output
#endif
