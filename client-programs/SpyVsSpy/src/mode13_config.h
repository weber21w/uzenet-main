#pragma once
/* Full source width; Mode13-like resident 4bpp ROM/RAM tiles. */
#define SPY_M13_WIDTH 256
#define SPY_M13_HEIGHT 224
#define SPY_M13_TOP 8
#define SPY_M13_RAM_TILES 64
#define SPY_M13_MAP_BYTES (33*28)
#define SPY_M13_STAGE 0x16000
#define SPY_M13_STAGE_MAP (SPY_M13_STAGE+2048+256)
#define SPY_M13_BG_MAP 0x18000
#define SPY_M13_KEYS 0x18400
#define SPY_M13_PREV_OAM 0x18500
#define SPY_M13_PALETTE 0x18600
#define SPY_M13_SPRITE_MAP 0x18620
#define SPY_M13_CELL_FLAGS 0x18700
#define SPY_M13_ZP 0xd9c
#define SPY_M13_PAGE4 (SPY_M13_ZP+256)
#define SPY_M13_PAGE7 (SPY_M13_PAGE4+64)
#define SPY_M13_CONTEXT (SPY_M13_PAGE7+16)
#define SPY_M13_BSS (SPY_M13_CONTEXT+144)

/* Source composition remains256x224. The192-line presentation omits only
 * source tile rows1,14,27,28, keeping room/HUD rows2..13 and15..26 at1:1. */
#ifndef SPY_FRAME_HEIGHT
#define SPY_FRAME_HEIGHT 224
#endif
#ifndef SPY_ACTIVE_LINES
#define SPY_ACTIVE_LINES SPY_FRAME_HEIGHT
#endif
