/*
 *  Uzebox Kernel - Video Mode 14
 *
 *  Game Boy-ish 160 pixel tile mode, with 2bpp and optional 4bpp profiles.
 *
 *  Scrolling sprite-enabled draft:
 *  - 160 pixels wide: 20 x 8x8 visible tiles
 *  - optional 32x32 linear scrolling tilemap
 *  - vertical resolution follows SCREEN_TILES_V * TILE_HEIGHT
 *  - optional physical scanline doubling via SCAN_LINE_DOUBLE
 *  - ROM and RAM background tiles
 *  - Mode-3-style RAM tile sprite compositing
 *  - 2bpp packed chunky tiles, 16 bytes per tile (4bpp: 32 bytes)
 *  - runtime palette lookup in SRAM, or legacy fixed 2bpp flash palette
 *  - 9 CPU cycles per output pixel target
 */
#pragma once
#ifndef VM14_SPI_SCANOUT
#define VM14_SPI_SCANOUT 0
#endif

/*
 * Support both normal installation as kernel/videoMode14 (VIDEO_MODE=14)
 * and a self-contained demo build through VIDEO_MODE=0 + VIDEO_MODE_PATH.
 */
#if (VIDEO_MODE == 0) && defined(VIDEO_MODE_PATH)
	#define VMODE_ASM_SOURCE QUOTE(VIDEO_MODE_PATH/videoMode14core.s)
	#define VMODE_C_SOURCE QUOTE(VIDEO_MODE_PATH/videoMode14.c)
	#define VMODE_C_PROTOTYPES QUOTE(VIDEO_MODE_PATH/videoMode14.h)
#else
	#define VMODE_ASM_SOURCE "videoMode14/videoMode14core.s"
	#define VMODE_C_SOURCE "videoMode14/videoMode14.c"
	#define VMODE_C_PROTOTYPES "videoMode14/videoMode14.h"
#endif
#define VMODE_FUNC sub_video_mode14

#ifndef TILE_WIDTH
	#define TILE_WIDTH 8
#endif

#ifndef TILE_HEIGHT
	#define TILE_HEIGHT 8
#endif

#if (TILE_WIDTH != 8)
	#error Video Mode 14 currently requires TILE_WIDTH == 8.
#endif
#if (TILE_HEIGHT != 8)
	#error Video Mode 14 currently requires TILE_HEIGHT == 8.
#endif

#ifndef VM14_SCROLL240
#define VM14_SCROLL240 0
#endif
#if VM14_SCROLL240
#define CYCLES_PER_PIXELS 6
#else
#define CYCLES_PER_PIXELS 9
#endif
#ifndef VM14_BPP
#define VM14_BPP 2
#endif
#if (VM14_BPP != 2) && (VM14_BPP != 4)
#error VM14_BPP must be 2 or 4.
#endif
#define VM14_TILE_BYTES (8 * VM14_BPP)
#define VM14_ROW_BYTES VM14_BPP
#define VM14_PIXELS_PER_BYTE (8 / VM14_BPP)
#define VM14_COLOR_MASK ((1 << VM14_BPP) - 1)
#define VM14_PALETTE_COLORS (1 << VM14_BPP)
/* SRAM lookup leaves Z available for the pipelined tile fetch. */
#ifndef VM14_RUNTIME_PALETTE
#define VM14_RUNTIME_PALETTE 1
#endif
#define VM14_LUT_BYTES (256 * VM14_PIXELS_PER_BYTE)
#define VM14_SPRITE_COLOR_BYTES VM14_TILE_BYTES
#define VM14_SPRITE_MASK_BYTES 8

/*
 * Mode 14 sprite ROM tiles may include an inline 1bpp mask after the 16-byte
 * 2bpp color tile. This is the preferred/default sprite format:
 *
 *     bytes 0..15   2bpp color
 *     bytes 16..23  1bpp opacity mask, bit 7 = x0 ... bit 0 = x7
 *
 * If disabled, sprite ROM tiles are 16 bytes and use color-key transparency.
 * RAM sprites, when enabled, always use the 16-byte RAM tile format and fall
 * back to color-key transparency.
 */
#ifndef VM14_SPRITE_INLINE_MASK
	#define VM14_SPRITE_INLINE_MASK 1
#endif

#if (VM14_SPRITE_INLINE_MASK != 0)
	#define VM14_SPRITE_TILE_BYTES (VM14_SPRITE_COLOR_BYTES + VM14_SPRITE_MASK_BYTES)
#else
	#define VM14_SPRITE_TILE_BYTES VM14_SPRITE_COLOR_BYTES
#endif
#if VM14_SCROLL240
#define VM14_PIXELS_H 240
#define VM14_SCREEN_TILES_H 30
#else
#define VM14_PIXELS_H 160
#define VM14_SCREEN_TILES_H 20
#endif
#define SCREEN_TILES_H VM14_SCREEN_TILES_H

/*
 * Enable a simple Game Boy-like scrolling map by default. The scanout keeps
 * the VRAM linear:
 *
 *     vram[y * VRAM_TILES_H + x]
 *
 * This is deliberately not Mode 3's interleaved scrolling VRAM layout.
 */
#ifndef SCROLLING
	#define SCROLLING 1
#endif

#ifndef VRAM_TILES_H
	#if (SCROLLING != 0)
		#define VRAM_TILES_H 32
	#else
		#define VRAM_TILES_H SCREEN_TILES_H
	#endif
#endif

#if (VRAM_TILES_H < SCREEN_TILES_H)
	#error VM14 requires VRAM_TILES_H >= SCREEN_TILES_H.
#endif
#if (VRAM_TILES_H > 32)
	#error VM14 scrolling currently expects VRAM_TILES_H <= 32 so scrollX fits in one byte.
#endif

/*
 * Vertical size follows the normal kernel convention:
 *
 *     logical source lines = SCREEN_TILES_V * TILE_HEIGHT
 *
 * If SCAN_LINE_DOUBLE is non-zero, each logical source line is emitted twice,
 * so the default physical FRAME_LINES value is doubled. For partial-height
 * modes, use SetRenderingParameters(first_line, lines) at runtime. Example:
 * SCREEN_TILES_V=13 gives 104 logical lines; call
 * SetRenderingParameters(first_line, 100), or 200 when SCAN_LINE_DOUBLE=1.
 */
#ifndef SCREEN_TILES_V
	#define SCREEN_TILES_V 18
#endif

#if (SCREEN_TILES_V < 1)
	#error SCREEN_TILES_V is too small.
#endif
#if ((SCREEN_TILES_V * TILE_HEIGHT) > 224)
	#warning VM14 logical source lines are above 224; this may exceed the usual visible-safe region.
#endif

#ifndef VRAM_TILES_V
	#if (SCROLLING != 0)
		#define VRAM_TILES_V 32
	#else
		#define VRAM_TILES_V SCREEN_TILES_V
	#endif
#endif

#if (VRAM_TILES_V < SCREEN_TILES_V)
	#error VM14 requires VRAM_TILES_V >= SCREEN_TILES_V.
#endif
#if (VRAM_TILES_V > 32)
	#error VM14 scrolling currently expects VRAM_TILES_V <= 32 so scrollY fits in one byte.
#endif

/* Compatibility with the first draft name. Prefer SCAN_LINE_DOUBLE. */
#ifndef SCAN_LINE_DOUBLE
	#ifdef VM14_SCANLINE_DOUBLE
		#define SCAN_LINE_DOUBLE VM14_SCANLINE_DOUBLE
	#else
		#define SCAN_LINE_DOUBLE 0
	#endif
#endif

#ifndef FRAME_LINES
	#if (SCAN_LINE_DOUBLE != 0)
		#define FRAME_LINES (SCREEN_TILES_V * TILE_HEIGHT * 2)
	#else
		#define FRAME_LINES (SCREEN_TILES_V * TILE_HEIGHT)
	#endif
#endif

#if (FRAME_LINES > 224)
	#warning VM14 physical FRAME_LINES is above 224; this may exceed the usual visible-safe region.
#endif

#ifndef FIRST_RENDER_LINE
	#define FIRST_RENDER_LINE ((224 - FRAME_LINES) / 2)
#endif

#if VM14_SCROLL240
/* The SPI demo uses its own 31-column palette window, not the legacy VRAM. */
#define VRAM_SIZE 1
#else
#define VRAM_SIZE (VRAM_TILES_H * VRAM_TILES_V)
#endif
#define VRAM_ADDR_SIZE 1
#define VRAM_PTR_TYPE char

/*
 * Horizontal active-video placement. Positive values move the whole visible
 * scanline to the right by adding cycles before active video and subtracting
 * them from the right border wait. Keep this <= 35 with the current timing.
 */
#ifndef VM14_ACTIVE_SHIFT_RIGHT
	#define VM14_ACTIVE_SHIFT_RIGHT 0
#endif

/*
 * Fixed compile-time palette. These are raw Uzebox DAC bytes and may be
 * overridden by the game Makefile, for example:
 *
 *     KERNEL_OPTIONS += -DVM14_COLOR0=209
 *     KERNEL_OPTIONS += -DVM14_COLOR1=203
 *     KERNEL_OPTIONS += -DVM14_COLOR2=197
 *     KERNEL_OPTIONS += -DVM14_COLOR3=191
 */
#ifndef VM14_COLOR0
	#define VM14_COLOR0 209
#endif
#ifndef VM14_COLOR1
	#define VM14_COLOR1 203
#endif
#ifndef VM14_COLOR2
	#define VM14_COLOR2 197
#endif
#ifndef VM14_COLOR3
	#define VM14_COLOR3 191
#endif

#ifndef VM14_BORDER_COLOR
	#define VM14_BORDER_COLOR 0
#endif

#ifndef VM14_LEFT_WAIT
	#define VM14_LEFT_WAIT 230
#endif
#ifndef VM14_RIGHT_WAIT
	#define VM14_RIGHT_WAIT 34
#endif

#define HSYNC_USABLE_CYCLES 225
#define OVERLAY_LINES 0

/*
 * Horizontal scrolling is coarse-only in this draft. scrollX is stored as a
 * pixel value for Mode-3-style API compatibility, but the scanout masks off
 * bits 0..2. Vertical scrolling is full 1-pixel fine scrolling.
 */
#ifndef VM14_FINE_X_SCROLL
	#define VM14_FINE_X_SCROLL 0
#endif
#if (VM14_FINE_X_SCROLL != 0)
	#error VM14_FINE_X_SCROLL is not implemented in this draft. Use coarse X scrolling.
#endif

/*
 * Pipelined scanout spaces the 8 pixels in each tile at the intended
 * 9-cycle cadence by fetching the next tile during the current tile's
 * spare pixel slots. If disabled, the older compact renderer is used.
 */
#ifndef VM14_PIPELINED_SCANOUT
	#define VM14_PIPELINED_SCANOUT VM14_RUNTIME_PALETTE
#endif
#if VM14_PIPELINED_SCANOUT && !VM14_RUNTIME_PALETTE
#error Pipelined scanout requires the SRAM palette lookup (Z is the tile pointer).
#endif
#if VM14_BPP == 4 && (!VM14_RUNTIME_PALETTE || !VM14_PIPELINED_SCANOUT || SCROLLING || FG_AUTO_PROCESS)
#error The 4bpp profile requires runtime palette, pipelining, SCROLLING=0 and FG_AUTO_PROCESS=0.
#endif
#if VM14_BPP == 4 && SCAN_LINE_DOUBLE
#error The 4bpp profile currently requires SCAN_LINE_DOUBLE=0.
#endif

/*
 * Sprites use the standard Mode 3 model:
 * - VRAM cells hold RAM tile numbers 0..RAM_TILES_COUNT-1, or ROM tile
 *   numbers biased by RAM_TILES_COUNT.
 * - touched ROM/user tiles are copied to temporary RAM tiles.
 * - the sprite pixels are composited into those RAM tiles.
 *
 * BlitSprite16() draws four consecutive 8x8 sprite tiles as one 16x16
 * metasprite and preserves the normal flags, bank selection, inline masks,
 * and foreground processing.
 *
 * Automatic sprite processing can also draw 16x16 metasprites when
 * SPRITE_SIZE_16 is set in SpriteStruct.flags. This intentionally consumes
 * bit 5, which had only been reserved in the previous draft.
 *
 * The C compositor clips sprites before entering the pixel loops, while still
 * keeping unsigned wrapped coordinates for negative left/top clipping. It also
 * keeps the one-cell destination cache, resolves vertical scroll/tile-row
 * values once per sprite row, and advances horizontal map coordinates
 * incrementally instead of recomputing them for every opaque pixel.
 */
#define SPRITES_ENABLED 1
#define SPRITE_STRUCT_SIZE 4

#ifndef RAM_TILES_COUNT
	#define RAM_TILES_COUNT 32
#endif
#if (RAM_TILES_COUNT > 127)
	#error VM14 currently expects RAM_TILES_COUNT <= 127 so ROM tile numbers remain compact.
#endif
#if (RAM_TILES_COUNT == 0) && (MAX_SPRITES > 0)
	#error Sprites are enabled but RAM_TILES_COUNT is zero.
#endif

#ifndef SPRITES_AUTO_PROCESS
	#define SPRITES_AUTO_PROCESS 1
#endif
#if (SPRITES_AUTO_PROCESS == 0)
	#define SPRITES_VSYNC_PROCESS 0
#endif

#ifndef SPRITES_VSYNC_PROCESS
	#define SPRITES_VSYNC_PROCESS 1
#endif

#ifndef RTLIST_ENABLE
	#define RTLIST_ENABLE 1
#endif

/*
 * Optional foreground-over-sprite processing.
 *
 * FG_AUTO_PROCESS == 1 enables one foreground layer. A sprite is affected by
 * this layer only when SPRITE_FG_LAYER1 is set in its flags. For every touched
 * RAM tile, the sprite part is drawn first, then foreground pixels from the
 * original ROM tile are restored into the RAM tile through a 1bpp mask.
 *
 * The foreground mask table is 8 bytes per masked tile:
 *     byte y, bit 7 = x0 ... bit 0 = x7
 *
 * SetFgMaskOffsets() uses normal ROM tile indices, not VRAM-biased values.
 */
#ifndef FG_AUTO_PROCESS
	#define FG_AUTO_PROCESS 0
#endif

#if (FG_AUTO_PROCESS > 1)
	#error VM14 currently implements only FG_AUTO_PROCESS 0 or 1.
#endif

#if (FG_AUTO_PROCESS != 0) && (RTLIST_ENABLE == 0)
	#error VM14 FG_AUTO_PROCESS requires RTLIST_ENABLE so original BG tiles can be recovered.
#endif

#ifndef SPRITE_RAM_ENABLE
	#define SPRITE_RAM_ENABLE 0
#endif

#ifndef VM14_SPRITE_TRANSPARENT_COLOR
	#define VM14_SPRITE_TRANSPARENT_COLOR 0
#endif

#define SPRITE_FLIP_X     1
#define SPRITE_FLIP_Y     2
#define SPRITE_OFF        4
#define SPRITE_RAM        8
#define SPRITE_FG_LAYER1  16
#define SPRITE_SIZE_16    32
#define SPRITE_SIZE_8     0
#define SPRITE_FLIP_X_BIT 0
#define SPRITE_FLIP_Y_BIT 1
#define SPRITE_OFF_BIT    2
#define SPRITE_RAM_BIT    3
#define SPRITE_FG_LAYER1_BIT 4
#define SPRITE_SIZE_16_BIT 5
#define SPRITE_BANK0 (0<<6)
#define SPRITE_BANK1 (1<<6)
#define SPRITE_BANK2 (2<<6)
#define SPRITE_BANK3 (3<<6)
