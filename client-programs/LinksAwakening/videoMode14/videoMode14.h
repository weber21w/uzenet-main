/*
 *  Uzebox Kernel - Video Mode 14 public interface
 */
#pragma once
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdbool.h>

extern u8 vram[];
extern u8 ram_tiles[];
extern u16 sprites_tile_banks[];

struct SpriteStruct
{
	u8 x;
	u8 y;
	u8 tileIndex;
	u8 flags;
};

struct BgRestoreStruct
{
	u8 *addr;
	u8 tileIndex;
};

#if (SPRITES_AUTO_PROCESS != 0)
extern struct SpriteStruct sprites[];
#endif

typedef struct {
	u8 overlayHeight;
	const char *overlayTileTable;
#if (SCROLLING != 0)
	u8 scrollX;
	u8 scrollY;
	u8 scrollHeight;
#endif
} ScreenType;

extern ScreenType Screen;

extern void SetTileTable(const char *tileData);
extern void SetFontTilesIndex(u8 firstFontTileIndex);
extern u8 GetTile(u8 x, u8 y);
extern void SetTile(char x, char y, unsigned int tileId);
extern void ClearVram(void);
#if VM14_RUNTIME_PALETTE
/* Copies VM14_PALETTE_COLORS raw DAC bytes from SRAM. Call during blanking;
 * the lookup is updated in place, so use a loading screen for large changes. */
extern void Vm14SetPalette(const u8 *colors);
#endif

/* Write a RAM tile index to VRAM. */
#define SetRamTile(x,y,i) SetTile((x),(y),(i)-RAM_TILES_COUNT)

#if (SCROLLING != 0)
/* Mode-3-style scrolling API. X is coarse-only: bits 0..2 are ignored. Y is fine. */
extern void Scroll(char dx, char dy);
extern void SetScrolling(char sx, char sy);
#endif

extern void SetSpritesTileTable(const char *spriteTileData);
extern void SetSpritesTileBank(u8 bankNo, const char *spriteTileData);

#if (FG_AUTO_PROCESS != 0)
extern u8 fg_overlap_start;
extern u8 fg_overlap_end;
extern u8 fg_occlude_start;
extern u8 fg_occlude_end;
extern void SetFgMaskTable(const char *maskData);
extern void SetFgMaskOffsets(u8 overlapStart, u8 overlapEnd, u8 occludeStart, u8 occludeEnd);
extern void BlitRomMask(u8 romTile, u8 ramTile, u8 maskTile);
#endif

extern void SetUserRamTilesCount(u8 count);
extern u8 *GetUserRamTile(u8 index);
extern void SetSpriteVisibility(bool visible);
extern void BlitSprite(u8 flags, u8 sprindex, u8 xpos, u8 ypos);
extern void BlitSprite16(u8 flags, u8 sprindex, u8 xpos, u8 ypos);

/*
 * When SPRITES_AUTO_PROCESS is enabled, setting SPRITE_SIZE_16 in
 * sprites[i].flags makes ProcessSprites() call BlitSprite16() for that entry.
 * Without SPRITE_SIZE_16, entries remain normal 8x8 sprites.
 */
#ifndef SPRITE_SIZE_16
#define SPRITE_SIZE_16 32
#endif
#ifndef SPRITE_SIZE_8
#define SPRITE_SIZE_8 0
#endif

extern void ProcessSprites(void);
extern void CopyFlashTile(u8 srcTile, u8 destTile);
extern void CopyRamTile(u8 srcTile, u8 destTile);
extern void RestoreBackground(void);
