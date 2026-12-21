/*
 *  Uzebox Kernel - Video Mode 14
 */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdbool.h>
#include "uzebox.h"
#include "intro.h"

#if INTRO_LOGO != 0
	#include "videoMode14/uzeboxlogo_8x8.pic.inc"
	#include "videoMode14/uzeboxlogo_8x8.map.inc"
#endif

extern u8 vram[];
extern u8 ram_tiles[];
extern u16 sprites_tile_banks[];
extern u8 free_tile_index;
extern u8 user_ram_tiles_c;
extern u8 user_ram_tiles_c_tmp;

#if (RTLIST_ENABLE != 0)
extern struct BgRestoreStruct ram_tiles_restore[];
#endif

#if (SPRITES_AUTO_PROCESS != 0)
extern struct SpriteStruct sprites[];
#endif

static bool sprites_on = true;

#if VM14_RUNTIME_PALETTE
extern u8 vm14_lut_ram[];
void Vm14SetPalette(const u8 *colors)
{
	for (u8 page = 0; page < VM14_PIXELS_PER_BYTE; ++page){
		u8 shift = 8 - VM14_BPP * (page + 1);
		for (u16 packed = 0; packed < 256; ++packed){
			vm14_lut_ram[(u16)page * 256 + packed] = colors[(packed >> shift) & VM14_COLOR_MASK];
		}
	}
}
#endif

static inline bool Vm14ClipSpriteRange(u8 pos, u8 extent, u8 limit, u8 *first, u8 *last)
{
	/*
	 * Sprite coordinates intentionally use unsigned wrap semantics, matching
	 * the usual Uzebox/Mode-3 convention for partially offscreen sprites:
	 *
	 *   pos 0..limit-1         visible from the left/top edge
	 *   pos 256-extent+1..255  visible as a negative wrapped coordinate
	 *   all other values       fully offscreen
	 */
	if (pos < limit){
		u8 visible = (u8)(limit - pos);

		*first = 0U;
		*last = (visible < extent) ? visible : extent;
		return (*last != 0U);
	}

	if (pos > (u8)(256U - (u16)extent)){
		*first = (u8)(256U - (u16)pos);
		*last = extent;
		return (*first < *last);
	}

	return false;
}

static inline u8 Vm14ReadPackedPixelPgm(const u8 *src, u8 x, u8 y)
{
	u8 b = pgm_read_byte(&src[(u16)y * VM14_ROW_BYTES + x / VM14_PIXELS_PER_BYTE]);
	u8 shift = 8 - VM14_BPP * (1 + x % VM14_PIXELS_PER_BYTE);
	return (b >> shift) & VM14_COLOR_MASK;
}

#if (SPRITE_RAM_ENABLE != 0)
static inline u8 Vm14ReadPackedPixelRam(const u8 *src, u8 x, u8 y)
{
	u8 b = src[(u16)y * VM14_ROW_BYTES + x / VM14_PIXELS_PER_BYTE];
	u8 shift = 8 - VM14_BPP * (1 + x % VM14_PIXELS_PER_BYTE);
	return (b >> shift) & VM14_COLOR_MASK;
}
#endif

static inline void Vm14WritePackedPixelRam(u8 *dst, u8 x, u8 y, u8 color)
{
	u8 *p = &dst[(u16)y * VM14_ROW_BYTES + x / VM14_PIXELS_PER_BYTE];
	u8 shift = 8 - VM14_BPP * (1 + x % VM14_PIXELS_PER_BYTE);
	u8 mask = VM14_COLOR_MASK << shift;
	*p = (u8)((*p & ~mask) | ((color & VM14_COLOR_MASK) << shift));
}

#if (SCROLLING != 0)
static inline u8 Vm14WrapScrollX(u8 x)
{
#if (VRAM_TILES_H < 32)
	const u8 max_x = (u8)(VRAM_TILES_H * TILE_WIDTH);
	while (x >= max_x){
		x -= max_x;
	}
#endif
	return x & 0xf8U;
}

static inline u8 Vm14ScrollHeightPixels8(void)
{
	return (u8)(Screen.scrollHeight * TILE_HEIGHT);
}
#endif

void SetUserRamTilesCount(u8 count)
{
	user_ram_tiles_c_tmp = count;
}

u8 *GetUserRamTile(u8 index)
{
	return ram_tiles + ((u16)index * VM14_TILE_BYTES);
}

void SetSpriteVisibility(bool visible)
{
	sprites_on = visible;
}

static inline u8 Vm14ReadSpritePixel(const u8 *src_pgm,
#if (SPRITE_RAM_ENABLE != 0)
	const u8 *src_ram,
#endif
	u8 flags, u8 x, u8 y)
{
	if ((flags & SPRITE_FLIP_X) != 0U){
		x = (u8)(7U - x);
	}
	if ((flags & SPRITE_FLIP_Y) != 0U){
		y = (u8)(7U - y);
	}

#if (SPRITE_RAM_ENABLE != 0)
	if (src_ram != 0){
		return Vm14ReadPackedPixelRam(src_ram, x, y);
	}
#endif
	return Vm14ReadPackedPixelPgm(src_pgm, x, y);
}

#if (VM14_SPRITE_INLINE_MASK != 0)
static inline bool Vm14SpriteInlineMaskDrawsPixel(const u8 *src_pgm, u8 flags, u8 x, u8 y)
{
	u8 maskByte;

	if (src_pgm == 0){
		return false;
	}

	if ((flags & SPRITE_FLIP_X) != 0U){
		x = (u8)(7U - x);
	}
	if ((flags & SPRITE_FLIP_Y) != 0U){
		y = (u8)(7U - y);
	}

	maskByte = pgm_read_byte(src_pgm + VM14_TILE_BYTES + y);

	return (maskByte & (0x80U >> x)) != 0U;
}
#endif

#if (FG_AUTO_PROCESS != 0)
extern u8 fg_table_lo;
extern u8 fg_table_hi;
extern u8 fg_overlap_start;
extern u8 fg_overlap_end;
extern u8 fg_occlude_start;
extern u8 fg_occlude_end;

#define VM14_FG_NONE    0U
#define VM14_FG_OVERLAP 1U
#define VM14_FG_OCCLUDE 2U

static inline bool Vm14RangeContains(u8 value, u8 start, u8 end)
{
	return (start <= end) && (value >= start) && (value <= end);
}

static inline u8 Vm14OriginalTileFromCell(u8 bt)
{
#if (RTLIST_ENABLE != 0)
	if ((bt < RAM_TILES_COUNT) && (bt >= user_ram_tiles_c)){
		return ram_tiles_restore[bt].tileIndex;
	}
#endif
	return bt;
}

static inline u8 Vm14ForegroundClassify(u8 originalTile, u8 flags, u8 *romTile, u8 *maskTile)
{
	u8 rtile;

	if ((flags & SPRITE_FG_LAYER1) == 0U){
		return VM14_FG_NONE;
	}

	if (originalTile < RAM_TILES_COUNT){
		return VM14_FG_NONE;
	}

	rtile = (u8)(originalTile - RAM_TILES_COUNT);
	*romTile = rtile;

	if (Vm14RangeContains(rtile, fg_occlude_start, fg_occlude_end)){
		return VM14_FG_OCCLUDE;
	}

	if (Vm14RangeContains(rtile, fg_overlap_start, fg_overlap_end)){
		*maskTile = (u8)(rtile - fg_overlap_start);
		return VM14_FG_OVERLAP;
	}

	return VM14_FG_NONE;
}

static inline void Vm14RememberFgBlit(u8 *count, u8 *ramList, u8 *romList, u8 *maskList, u8 ramTile, u8 romTile, u8 maskTile)
{
	u8 i;

	for (i = 0U; i < *count; i++){
		if ((ramList[i] == ramTile) && (romList[i] == romTile) && (maskList[i] == maskTile)){
			return;
		}
	}

	if (*count < 4U){
		ramList[*count] = ramTile;
		romList[*count] = romTile;
		maskList[*count] = maskTile;
		(*count)++;
	}
}
#endif

static inline u8 Vm14PrepareSpriteRamTile(u16 ramPtr)
{
	u8 bt = vram[ramPtr];

	if ((bt >= RAM_TILES_COUNT) || (bt < user_ram_tiles_c)){
		if (free_tile_index >= RAM_TILES_COUNT){
			return 0xffU;
		}

		if (bt >= RAM_TILES_COUNT){
			CopyFlashTile((u8)(bt - RAM_TILES_COUNT), free_tile_index);
		}else{
			CopyRamTile(bt, free_tile_index);
		}

#if (RTLIST_ENABLE != 0)
		ram_tiles_restore[free_tile_index].addr = &vram[ramPtr];
		ram_tiles_restore[free_tile_index].tileIndex = bt;
#endif
		vram[ramPtr] = free_tile_index;
		bt = free_tile_index;
		free_tile_index++;
	}

	if ((bt < user_ram_tiles_c) || (bt >= RAM_TILES_COUNT)){
		return 0xffU;
	}

	return bt;
}

#if (SCROLLING != 0)
static inline u8 Vm14WrappedMapXFromScreenX(u8 screenX)
{
#if (VRAM_TILES_H < 32)
	const u16 maxX = (u16)(VRAM_TILES_H * TILE_WIDTH);
	u16 mapX = (u16)screenX + (Screen.scrollX & 0xf8U);

	while (mapX >= maxX){
		mapX -= maxX;
	}

	return (u8)mapX;
#else
	return (u8)(screenX + (Screen.scrollX & 0xf8U));
#endif
}

static inline u8 Vm14WrappedMapYFromScreenY(u8 screenY)
{
	u8 maxY = (u8)(Screen.scrollHeight * TILE_HEIGHT);

	if (maxY != 0U){
		u16 mapY = (u16)screenY + Screen.scrollY;

		while (mapY >= maxY){
			mapY -= maxY;
		}

		return (u8)mapY;
	}

	return (u8)(screenY + Screen.scrollY);
}
#endif

void BlitSprite(u8 flags, u8 sprindex, u8 xpos, u8 ypos)
{
	u8 px;
	u8 py;
	u8 pxStart;
	u8 pxEnd;
	u8 pyStart;
	u8 pyEnd;
	u8 mapXStart;
	const u8 *src_pgm;
	u8 bank = (u8)(flags >> 6);
#if (SPRITE_RAM_ENABLE != 0)
	u8 *src_ram = 0;
#endif
	u16 cachedRamPtr = 0xffffU;
	u8 cachedRt = 0xffU;
#if (FG_AUTO_PROCESS != 0)
	u8 fgCount = 0U;
	u8 fgRamTile[4];
	u8 fgRomTile[4];
	u8 fgMaskTile[4];
	u8 cachedFgMode = VM14_FG_NONE;
	u8 cachedFgRom = 0U;
	u8 cachedFgMask = 0U;
#endif

	if ((flags & SPRITE_OFF) != 0U){
		return;
	}

	if (!Vm14ClipSpriteRange(xpos, TILE_WIDTH, (u8)(SCREEN_TILES_H * TILE_WIDTH), &pxStart, &pxEnd)){
		return;
	}
	if (!Vm14ClipSpriteRange(ypos, TILE_HEIGHT, (u8)(SCREEN_TILES_V * TILE_HEIGHT), &pyStart, &pyEnd)){
		return;
	}

#if (SPRITE_RAM_ENABLE != 0)
	if ((flags & SPRITE_RAM) != 0U){
		src_ram = ram_tiles + ((u16)sprindex * VM14_TILE_BYTES);
		src_pgm = 0;
	}else
#endif
	{
		src_pgm = (const u8 *)sprites_tile_banks[bank];
		src_pgm += (u16)sprindex * VM14_SPRITE_TILE_BYTES;
	}

	/*
	 * The horizontal map position advances by exactly one pixel across every
	 * source row. Resolve the clipped row start once, then increment it in the
	 * inner loop instead of re-running scroll/wrap arithmetic per opaque pixel.
	 */
#if (SCROLLING != 0)
	mapXStart = Vm14WrappedMapXFromScreenX((u8)(xpos + pxStart));
#else
	mapXStart = (u8)(xpos + pxStart);
#endif

	for (py = pyStart; py < pyEnd; py++){
		u8 screenY = (u8)(ypos + py);
		u8 mapY;
		u8 tileY;
		u8 dstY;
		u8 mapX = mapXStart;
		u16 ramRow;

		/* Vertical scroll/tile-row work is constant across this source row. */
#if (SCROLLING != 0)
		mapY = Vm14WrappedMapYFromScreenY(screenY);
#else
		mapY = screenY;
#endif
		tileY = (u8)(mapY >> 3);
		dstY = (u8)(mapY & 7U);

		if (tileY >= VRAM_TILES_V){
			continue;
		}

		ramRow = (u16)tileY * VRAM_TILES_H;

		for (px = pxStart; px < pxEnd; px++){
			u8 pixelMapX = mapX;
			u8 color;
			u8 tileX;
			u8 dstX;
			u16 ramPtr;
			u8 rt;
#if (FG_AUTO_PROCESS != 0)
			u8 fgMode;
			u8 fgRom;
			u8 fgMask;
#endif

			/* Advance even when the sprite pixel is transparent. */
			mapX++;
#if ((SCROLLING != 0) && (VRAM_TILES_H < 32))
			if (mapX >= (u8)(VRAM_TILES_H * TILE_WIDTH)){
				mapX = 0U;
			}
#endif

#if (VM14_SPRITE_INLINE_MASK != 0)
			if (src_pgm != 0){
				/* ROM sprites with inline masks can reject transparent pixels
				 * before the 2bpp color fetch. RAM sprites still use the
				 * color-key path below.
				 */
				if (!Vm14SpriteInlineMaskDrawsPixel(src_pgm, flags, px, py)){
					continue;
				}
			}
#endif

			color = Vm14ReadSpritePixel(src_pgm,
#if (SPRITE_RAM_ENABLE != 0)
				src_ram,
#endif
				flags, px, py);

#if (VM14_SPRITE_INLINE_MASK != 0)
			if (src_pgm == 0)
#endif
			{
				if (color == VM14_SPRITE_TRANSPARENT_COLOR){
					continue;
				}
			}

			tileX = (u8)(pixelMapX >> 3);
			dstX = (u8)(pixelMapX & 7U);

			if (tileX >= VRAM_TILES_H){
				continue;
			}

			ramPtr = ramRow + tileX;

			if (ramPtr != cachedRamPtr){
				cachedRamPtr = ramPtr;

#if (FG_AUTO_PROCESS != 0)
				{
					u8 originalTile = Vm14OriginalTileFromCell(vram[ramPtr]);
					cachedFgRom = 0U;
					cachedFgMask = 0U;
					cachedFgMode = Vm14ForegroundClassify(originalTile, flags, &cachedFgRom, &cachedFgMask);
				}

				if (cachedFgMode == VM14_FG_OCCLUDE){
					cachedRt = 0xffU;
					continue;
				}
#endif

				cachedRt = Vm14PrepareSpriteRamTile(ramPtr);
			}

#if (FG_AUTO_PROCESS != 0)
			fgMode = cachedFgMode;
			fgRom = cachedFgRom;
			fgMask = cachedFgMask;
#endif

			rt = cachedRt;

			if (rt == 0xffU){
				continue;
			}

			Vm14WritePackedPixelRam(ram_tiles + ((u16)rt * VM14_TILE_BYTES), dstX, dstY, color);

#if (FG_AUTO_PROCESS != 0)
			if (fgMode == VM14_FG_OVERLAP){
				Vm14RememberFgBlit(&fgCount, fgRamTile, fgRomTile, fgMaskTile, rt, fgRom, fgMask);
			}
#endif
		}
	}

#if (FG_AUTO_PROCESS != 0)
	if ((fg_table_lo | fg_table_hi) != 0U){
		for (px = 0U; px < fgCount; px++){
			BlitRomMask(fgRomTile[px], fgRamTile[px], fgMaskTile[px]);
		}
	}
#endif
}


void BlitSprite16(u8 flags, u8 sprindex, u8 xpos, u8 ypos)
{
	u8 top;
	u8 bottom;
	u8 left;
	u8 right;
	u8 clipA;
	u8 clipB;

	/*
	 * Draw a 16x16 metasprite from four consecutive 8x8 sprite tiles:
	 *
	 *     sprindex + 0   sprindex + 1
	 *     sprindex + 2   sprindex + 3
	 *
	 * The normal 8x8 BlitSprite() path still handles clipping, scrolling,
	 * foreground priority, inline masks, RAM tiles, banks, and transparency.
	 * For flipped metasprites, the quadrant order is swapped while preserving
	 * the flip flags so each 8x8 quadrant is mirrored in place too.
	 */
	if ((flags & SPRITE_OFF) != 0U){
		return;
	}

	if (!Vm14ClipSpriteRange(xpos, (u8)(TILE_WIDTH * 2U), (u8)(SCREEN_TILES_H * TILE_WIDTH), &clipA, &clipB)){
		return;
	}
	if (!Vm14ClipSpriteRange(ypos, (u8)(TILE_HEIGHT * 2U), (u8)(SCREEN_TILES_V * TILE_HEIGHT), &clipA, &clipB)){
		return;
	}

	if ((flags & SPRITE_FLIP_Y) != 0U){
		top = 2U;
		bottom = 0U;
	}else{
		top = 0U;
		bottom = 2U;
	}

	if ((flags & SPRITE_FLIP_X) != 0U){
		left = 1U;
		right = 0U;
	}else{
		left = 0U;
		right = 1U;
	}

	BlitSprite(flags, (u8)(sprindex + top + left), xpos, ypos);
	BlitSprite(flags, (u8)(sprindex + top + right), (u8)(xpos + TILE_WIDTH), ypos);
	BlitSprite(flags, (u8)(sprindex + bottom + left), xpos, (u8)(ypos + TILE_HEIGHT));
	BlitSprite(flags, (u8)(sprindex + bottom + right), (u8)(xpos + TILE_WIDTH), (u8)(ypos + TILE_HEIGHT));
}

#if (SCROLLING != 0)
void Scroll(char dx, char dy)
{
	u8 scmax = Vm14ScrollHeightPixels8();

#if (VRAM_TILES_H < 32)
	{
		s16 x = (s16)Screen.scrollX + (s8)dx;
		const s16 max_x = (s16)(VRAM_TILES_H * TILE_WIDTH);
		while (x < 0){ x += max_x; }
		while (x >= max_x){ x -= max_x; }
		Screen.scrollX = Vm14WrapScrollX((u8)x);
	}
#else
	Screen.scrollX = Vm14WrapScrollX((u8)(Screen.scrollX + (u8)dx));
#endif
	Screen.scrollY += (u8)dy;

	if (scmax != 0U){
		if (Screen.scrollY >= scmax){
			if ((s8)dy >= 0){
				Screen.scrollY -= scmax;
			}else{
				Screen.scrollY += scmax;
			}
		}
	}
}

void SetScrolling(char sx, char sy)
{
	u16 symax = (u16)Screen.scrollHeight * TILE_HEIGHT;

	Screen.scrollX = Vm14WrapScrollX((u8)sx);

	if ((u8)sy < symax){
		Screen.scrollY = (u8)sy;
	}
}
#endif

#if (SPRITES_AUTO_PROCESS != 0)
void ProcessSprites(void)
{
	u8 i;

	user_ram_tiles_c = user_ram_tiles_c_tmp;
	free_tile_index = user_ram_tiles_c;
	/* Hiding sprites must also retire the previous frame's temporary tiles.
	 * Otherwise scanout re-applies stale restore entries during room loads. */
	if (!sprites_on){
		return;
	}

	for (i = 0U; i < MAX_SPRITES; i++){
		if ((sprites[i].flags & SPRITE_SIZE_16) != 0U){
			BlitSprite16(sprites[i].flags, sprites[i].tileIndex, sprites[i].x, sprites[i].y);
		}else{
			BlitSprite(sprites[i].flags, sprites[i].tileIndex, sprites[i].x, sprites[i].y);
		}
	}

#if (SPRITES_VSYNC_PROCESS != 0)
	RestoreBackground();
#endif
}
#endif

void DisplayLogo(void)
{
#if INTRO_LOGO != 0
	/* Placeholder. A Mode 14 logo asset needs 2bpp / 16-byte tiles. */
	ClearVram();
	WaitVsync(30);
#endif
}

void InitializeVideoMode(void)
{
#if !GAUNTLET_STREAM
#if VM14_RUNTIME_PALETTE
	u8 colors[VM14_PALETTE_COLORS];
	for (u8 c = 0; c < VM14_PALETTE_COLORS; ++c){
		colors[c] = c == 0 ? VM14_COLOR0 : c == 1 ? VM14_COLOR1 : c == 2 ? VM14_COLOR2 : VM14_COLOR3;
	}
	Vm14SetPalette(colors);
#endif
#if (SPRITES_AUTO_PROCESS != 0)
	u8 i;
#endif

	ClearVram();

#if (SCROLLING != 0)
	Screen.overlayHeight = 0U;
	Screen.overlayTileTable = 0;
	Screen.scrollX = 0U;
	Screen.scrollY = 0U;
	Screen.scrollHeight = VRAM_TILES_V;
#else
	Screen.overlayHeight = 0U;
	Screen.overlayTileTable = 0;
#endif

#if (SPRITES_AUTO_PROCESS != 0)
	for (i = 0U; i < MAX_SPRITES; i++){
		sprites[i].x = SCREEN_TILES_H * TILE_WIDTH;
		sprites[i].y = SCREEN_TILES_V * TILE_HEIGHT;
	}
#endif


#if (FG_AUTO_PROCESS != 0)
	fg_overlap_start = 1U;
	fg_overlap_end = 0U;
	fg_occlude_start = 1U;
	fg_occlude_end = 0U;
#endif

	free_tile_index = 0U;
	user_ram_tiles_c = 0U;
	user_ram_tiles_c_tmp = 0U;
#endif
}

void VideoModeVsync(void)
{
#if ((SPRITES_AUTO_PROCESS != 0) && (SPRITES_VSYNC_PROCESS != 0))
	ProcessSprites();
#endif
}
