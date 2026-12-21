#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include <spiram.h>
#include <sdBase.h>
#include "Barbarian.h"
#include "barbarian_clock.h"
#include "network/barbarian_net.h"
#include "data/sfx-dir.inc"

#if BARB_DEBUG_FLASH_SPRITE_SOURCE
#include "data/debug-sprite-spanfmt-data.inc"
#endif


unsigned char workBuf[512];
BarbSprite spr[BARB_NUM_SPRITES];
u8 nextSprite;

static BarbarianState barb;
#include "data/source-round-reset.inc"
#if !BARB_DEBUG_WALK_SPRITE
static u8 barbHeldPoseA;
static u8 barbHeldPoseB;
#endif

#ifndef BARB_NOINLINE
#define BARB_NOINLINE __attribute__((noinline))
#endif

#ifndef BARB_M748_TEST_PATTERN
#define BARB_M748_TEST_PATTERN 0
#endif

#ifndef BARB_M748_FULL_DEMO_TEST
#define BARB_M748_FULL_DEMO_TEST 0
#endif

#ifndef BARB_M748_FULL_ROW_TABLE
#define BARB_M748_FULL_ROW_TABLE 0
#endif

#ifndef BARB_DEBUG_BG_CYCLE
#define BARB_DEBUG_BG_CYCLE 0
#endif

#ifndef BARB_RESTORE_SKIP_REDRAW_SPANS
#define BARB_RESTORE_SKIP_REDRAW_SPANS 0
#endif

#ifndef BARB_DEBUG_RENDER_INTERVAL
#define BARB_DEBUG_RENDER_INTERVAL 1
#endif
#ifndef BARB_RENDER_FIRST
#define BARB_RENDER_FIRST 1
#endif

#ifndef BARB_DEBUG_SPI_STATS
#define BARB_DEBUG_SPI_STATS 0
#endif

#ifndef BARB_DEBUG_AUDIO_SERVICE
#define BARB_DEBUG_AUDIO_SERVICE 1
#endif

#if BARB_DEBUG_WALK_SPRITE
static u8 barbDebugRenderPhase;
#endif

static void BarbarianLoadSpritesToSpi(void);

static u8 rowsel[] = {
	0U,
	255U
};

#if BARB_M748_FULL_DEMO_TEST || BARB_M748_FULL_ROW_TABLE
#define BARB_M74_ALLOC_ROWS 27U
#else
#define BARB_M74_ALLOC_ROWS BARB_M74_ROWS
#endif
static m74_mode4_vram_t vramrow[BARB_M74_ALLOC_ROWS];
static u8 barbLineBuf[BARB_FB_ROW_BYTES];
#define barbSpriteCache workBuf
static const char barbUzeFilename[] PROGMEM = "BARBARIAUZE";
static u32 barbUzeFirstSector;
static u32 sdSector;
static u16 sdBytePos;
static u8 sdCacheValid;
static u8 barbSpriteCacheId = 0xFFU;
static u16 barbSpriteCacheLength;
#if BARB_DEBUG_WALK_SPRITE
typedef struct{
	u8 y;
	u8 x0;
	u8 x1;
} BarbDirtySpan;

static BarbDirtySpan barbDirtySpan[BARB_MAX_DIRTY_SPANS];
static u8 barbDirtySpanCount;
static BarbDirtySpan barbCurrentSpan[BARB_MAX_DIRTY_SPANS];
static u8 barbCurrentSpanCount;
#else
static BarbDirtyList barbDirty[1];
#endif
static u16 barbSpiCycleBudget;
static u8 barbBulkSpi;
static u8 barbLastFrameVsyncs;
#if BARB_DEBUG_SPI_STATS
#define BARB_STAT_NONE		0u
#define BARB_STAT_RESTORE	1u
#define BARB_STAT_DRAW		2u
#define BARB_STAT_SPRITE	3u
#define BARB_STAT_AUDIO		4u
static u8 barbStatMode;
static u16 barbStatRestoreOps;
static u16 barbStatRestoreBytes;
static u16 barbStatDrawOps;
static u16 barbStatDrawBytes;
static u16 barbStatSpriteOps;
static u16 barbStatSpriteBytes;
static u16 barbStatAudioOps;
static u16 barbStatAudioBytes;
#endif
#if BARB_DEBUG_WALK_SPRITE
static u16 barbDebugAnimFrame;
#endif

#include "barbarian_audio.h"
static u8 BarbarianVideoDisableForBulkSpi(void);
static void BarbarianVideoRestoreAfterBulkSpi(u8 enabled);
static void BarbarianSdStart(u32 pos);
static u8 BarbarianSdReadU8(void);
static void BarbarianMixPlayChannel(s8 channel, u8 sfx, s8 loops);
static void BarbarianMixHaltChannel(s8 channel);

#if BARB_M748_FULL_DEMO_TEST || BARB_M748_FULL_ROW_TABLE
static u16 const vramrow_offs[32U] PROGMEM = {
	(u16)(&vramrow[ 0]),
	(u16)(&vramrow[ 1]),
	(u16)(&vramrow[ 2]),
	(u16)(&vramrow[ 3]),
	(u16)(&vramrow[ 4]),
	(u16)(&vramrow[ 5]),
	(u16)(&vramrow[ 6]),
	(u16)(&vramrow[ 7]),
	(u16)(&vramrow[ 8]),
	(u16)(&vramrow[ 9]),
	(u16)(&vramrow[10]),
	(u16)(&vramrow[11]),
	(u16)(&vramrow[12]),
	(u16)(&vramrow[13]),
	(u16)(&vramrow[14]),
	(u16)(&vramrow[15]),
	(u16)(&vramrow[16]),
	(u16)(&vramrow[17]),
	(u16)(&vramrow[18]),
	(u16)(&vramrow[19]),
	(u16)(&vramrow[20]),
	(u16)(&vramrow[21]),
	(u16)(&vramrow[22]),
	(u16)(&vramrow[23]),
	(u16)(&vramrow[24]),
	(u16)(&vramrow[25]),
	(u16)(&vramrow[26]),
	(u16)(&vramrow[26]),
	(u16)(&vramrow[26]),
	(u16)(&vramrow[26]),
	(u16)(&vramrow[26]),
	(u16)(&vramrow[26])
};
#else
static u16 const vramrow_offs[32U] PROGMEM = {
	(u16)(&vramrow[ 0]),
	(u16)(&vramrow[ 1]),
	(u16)(&vramrow[ 2]),
	(u16)(&vramrow[ 3]),
	(u16)(&vramrow[ 4]),
	(u16)(&vramrow[ 5]),
	(u16)(&vramrow[ 6]),
	(u16)(&vramrow[ 7]),
	(u16)(&vramrow[ 8]),
	(u16)(&vramrow[ 9]),
	(u16)(&vramrow[10]),
	(u16)(&vramrow[11]),
	(u16)(&vramrow[12]),
	(u16)(&vramrow[13]),
	(u16)(&vramrow[14]),
	(u16)(&vramrow[14]),
	(u16)(&vramrow[14]),
	(u16)(&vramrow[14]),
	(u16)(&vramrow[14]),
	(u16)(&vramrow[14]),
	(u16)(&vramrow[14]),
	(u16)(&vramrow[14]),
	(u16)(&vramrow[14]),
	(u16)(&vramrow[14]),
	(u16)(&vramrow[14]),
	(u16)(&vramrow[14]),
	(u16)(&vramrow[14]),
	(u16)(&vramrow[14]),
	(u16)(&vramrow[14]),
	(u16)(&vramrow[14]),
	(u16)(&vramrow[14]),
	(u16)(&vramrow[14])
};
#endif

static const unsigned char res_pal[16] PROGMEM = {
	0x0, 0xb7, 0x52, 0x7, 0x66, 0x4a, 0x49, 0xcb,
	0xda, 0xc, 0x15, 0x1d, 0x5b, 0x1, 0x8, 0x51
};

static void BarbarianMemClear(u8 *p, u16 len){
	while(len--)
		*p++ = 0U;
}

static void BarbarianSpiFrameBudgetReset(void){
	barbSpiCycleBudget = BARB_SPI_FRAME_BUDGET;
}

static void BarbarianSpiYieldIfNeeded(u16 cycles){
#if BARB_SPI_YIELD_ENABLE
	if(barbBulkSpi)
		return;
	if(cycles > barbSpiCycleBudget){
		WaitVsync(1);
		BarbarianSpiFrameBudgetReset();
	}
	if(cycles > barbSpiCycleBudget)
		barbSpiCycleBudget = 0U;
	else
		barbSpiCycleBudget -= cycles;
#else
	(void)cycles;
#endif
}

static u16 BarbarianSpiCopyCycles(u8 bytes, u8 read, u8 write){
	u16 c = 0U;
	if(read)
		c += BARB_SPI_SEQ_SETUP_CYCLES + ((u16)bytes * BARB_SPI_BYTE_CYCLES);
	if(write)
		c += BARB_SPI_SEQ_SETUP_CYCLES + ((u16)bytes * BARB_SPI_BYTE_CYCLES);
	return c;
}

#if BARB_DEBUG_SPI_STATS
static void BarbarianDebugStatsReset(void){
	barbStatMode = BARB_STAT_NONE;
	barbStatRestoreOps = 0U;
	barbStatRestoreBytes = 0U;
	barbStatDrawOps = 0U;
	barbStatDrawBytes = 0U;
	barbStatSpriteOps = 0U;
	barbStatSpriteBytes = 0U;
	barbStatAudioOps = 0U;
	barbStatAudioBytes = 0U;
}

static void BarbarianDebugStatAdd(u8 bytes){
	switch(barbStatMode){
		case BARB_STAT_RESTORE:
			barbStatRestoreOps++;
			barbStatRestoreBytes += bytes;
			break;
		case BARB_STAT_DRAW:
			barbStatDrawOps++;
			barbStatDrawBytes += bytes;
			break;
		case BARB_STAT_SPRITE:
			barbStatSpriteOps++;
			barbStatSpriteBytes += bytes;
			break;
		case BARB_STAT_AUDIO:
			barbStatAudioOps++;
			barbStatAudioBytes += bytes;
			break;
		default:
			break;
	}
}
#else
static void BarbarianDebugStatsReset(void){}
#define BarbarianDebugStatAdd(bytes) do{ (void)(bytes); }while(0)
#endif

static void BarbarianSpiReadBytes(u32 addr, u8 *dst, u8 len){
	BarbarianAudioRefill();
	BarbarianAudioBusWait();
	if(len == 0U)
		return;

	BarbarianSpiYieldIfNeeded(BarbarianSpiCopyCycles(len, 1U, 0U));
	BarbarianDebugStatAdd(len);
	SpiRamReadInto((u8)(addr >> 16), (u16)addr, dst, len);
}

static void BarbarianSpiWriteBytes(u32 addr, const u8 *src, u8 len){
	BarbarianAudioRefill();
	BarbarianAudioBusWait();
	if(len == 0U)
		return;

	BarbarianSpiYieldIfNeeded(BarbarianSpiCopyCycles(len, 0U, 1U));
	BarbarianDebugStatAdd(len);
	SpiRamWriteFrom((u8)(addr >> 16), (u16)addr, (u8*)src, len);
}


#include "barbarian_audio.inc"

static void BarbarianRectAlignClip(BarbRect *r){
	u8 x2;
	u8 y2;

	if(r->x >= BARB_VIEW_W || r->y >= BARB_VIEW_H){
		r->w = 0U;
		r->h = 0U;
		return;
	}

	x2 = r->x + r->w;
	y2 = r->y + r->h;
	if(x2 > BARB_VIEW_W)
		x2 = BARB_VIEW_W;
	if(y2 > BARB_VIEW_H)
		y2 = BARB_VIEW_H;

	/* 4bpp byte-aligned dirty rectangles. */
	if(r->x & 1U){
		r->x--;
	}
	if(x2 & 1U){
		x2++;
		if(x2 > BARB_VIEW_W)
			x2 = BARB_VIEW_W;
	}

	r->w = x2 - r->x;
	r->h = y2 - r->y;
}

static u8 BarbarianRectsTouchOrOverlap(const BarbRect *a, const BarbRect *b){
	u8 ax2 = a->x + a->w;
	u8 ay2 = a->y + a->h;
	u8 bx2 = b->x + b->w;
	u8 by2 = b->y + b->h;

	/* Treat touching byte-aligned edges as mergeable. This is important for
	 * moving sprites: previous and current positions are usually only a few
	 * pixels apart, and committing one union rect is cheaper than committing
	 * old + new separately. */
	if(ax2 < b->x || bx2 < a->x)
		return 0U;
	if(ay2 < b->y || by2 < a->y)
		return 0U;
	return 1U;
}

static void BarbarianRectUnion(BarbRect *a, const BarbRect *b){
	u8 ax2 = a->x + a->w;
	u8 ay2 = a->y + a->h;
	u8 bx2 = b->x + b->w;
	u8 by2 = b->y + b->h;
	u8 x1 = a->x;
	u8 y1 = a->y;
	u8 x2;
	u8 y2;

	if(b->x < x1)
		x1 = b->x;
	if(b->y < y1)
		y1 = b->y;
	x2 = ax2;
	if(bx2 > x2)
		x2 = bx2;
	y2 = ay2;
	if(by2 > y2)
		y2 = by2;

	a->x = x1;
	a->y = y1;
	a->w = x2 - x1;
	a->h = y2 - y1;
}

static void BarbarianRectListAdd(BarbDirtyList *dl, BarbRect r){
	u8 i;

	BarbarianRectAlignClip(&r);
	if(r.w == 0U || r.h == 0U)
		return;

	/* Coalesce aggressively. The SPI setup cost is high enough that a slightly
	 * larger rectangle is normally cheaper than separate transactions. */
	i = 0U;
	while(i < dl->count){
		if(BarbarianRectsTouchOrOverlap(&dl->rect[i], &r)){
			BarbarianRectUnion(&r, &dl->rect[i]);
			dl->rect[i] = dl->rect[--dl->count];
			BarbarianRectAlignClip(&r);
			i = 0U;
		}else{
			i++;
		}
	}

	if(dl->count >= BARB_MAX_DIRTY_RECTS){
		dl->rect[0].x = 0U;
		dl->rect[0].y = 0U;
		dl->rect[0].w = BARB_VIEW_W;
		dl->rect[0].h = BARB_VIEW_H;
		dl->count = 1U;
		return;
	}

	dl->rect[dl->count++] = r;
}

#if BARB_DEBUG_WALK_SPRITE
static void BarbarianDirtyClear(void){
	barbDirtySpanCount = 0U;
}

static void BarbarianCurrentSpanClear(void){
	barbCurrentSpanCount = 0U;
}

static void BarbarianSpanListAdd(BarbDirtySpan *list, u8 *count, u8 y, u8 x0, u8 x1){
	u8 i;

	if(y >= BARB_VIEW_H || x0 >= x1)
		return;

	/* Keep spans byte-aligned for 4bpp restore. x1 is exclusive. */
	x0 &= 0xFEU;
	x1 = (u8)((x1 + 1U) & 0xFEU);
	if(x1 > BARB_VIEW_W)
		x1 = BARB_VIEW_W;
	if(x0 >= x1)
		return;

	/* Merge only true overlap / contact on the same row. Do not collapse
	 * far-apart sprites into a huge line restore. */
	for(i = 0U; i < *count; i++){
		if(list[i].y == y){
			if(x0 <= list[i].x1 && x1 >= list[i].x0){
				if(x0 < list[i].x0)
					list[i].x0 = x0;
				if(x1 > list[i].x1)
					list[i].x1 = x1;
				return;
			}
		}
	}

	if(*count < BARB_MAX_DIRTY_SPANS){
		list[*count].y = y;
		list[*count].x0 = x0;
		list[*count].x1 = x1;
		(*count)++;
	}
}

static void BarbarianDirtySpanAdd(u8 y, u8 x0, u8 x1){
	BarbarianSpanListAdd(barbDirtySpan, &barbDirtySpanCount, y, x0, x1);
}

static void BarbarianCurrentSpanAdd(u8 y, u8 x0, u8 x1){
	BarbarianSpanListAdd(barbCurrentSpan, &barbCurrentSpanCount, y, x0, x1);
}

static void BarbarianDirtyAdd(u8 index, BarbRect r){
	u8 y;
	u8 y2;

	(void)index;
	BarbarianRectAlignClip(&r);
	if(r.w == 0U || r.h == 0U)
		return;
	y2 = r.y + r.h;
	for(y = r.y; y < y2; y++)
		BarbarianDirtySpanAdd(y, r.x, (u8)(r.x + r.w));
}

#else
static void BarbarianDirtyClear(void){
	barbDirty[0].count = 0U;
}

static void BarbarianDirtyAdd(u8 index, BarbRect r){
	BarbarianRectListAdd(&barbDirty[index], r);
}
#endif

static void BarbarianActiveReadBytes(u8 y, u8 startByte, u8 *dst, u8 len){
	u8 copy;
	u8 i;
	u8 pos = 0U;
	u32 addr;

	if(startByte < BARB_M74_SRAM_ROW_BYTES){
		copy = len;
		if((u8)(startByte + copy) > BARB_M74_SRAM_ROW_BYTES)
			copy = BARB_M74_SRAM_ROW_BYTES - startByte;
		for(i = 0U; i < copy; i++)
			dst[pos++] = vramrow[y >> 3].data[((u16)(y & 7U) * BARB_M74_SRAM_ROW_BYTES) + startByte + i];
		startByte += copy;
		len -= copy;
	}

	if(len){
		addr = BARB_SPIVRAM_DISPLAY + ((u32)y * BARB_SPI_ROW_BYTES) + (startByte - BARB_M74_SRAM_ROW_BYTES);
		BarbarianSpiReadBytes(addr, &dst[pos], len);
	}
}

static void BarbarianActiveWriteBytes(u8 y, u8 startByte, const u8 *src, u8 len){
	u8 copy;
	u8 i;
	u8 pos = 0U;
	u32 addr;

	if(startByte < BARB_M74_SRAM_ROW_BYTES){
		copy = len;
		if((u8)(startByte + copy) > BARB_M74_SRAM_ROW_BYTES)
			copy = BARB_M74_SRAM_ROW_BYTES - startByte;
		for(i = 0U; i < copy; i++)
			vramrow[y >> 3].data[((u16)(y & 7U) * BARB_M74_SRAM_ROW_BYTES) + startByte + i] = src[pos++];
		startByte += copy;
		len -= copy;
	}

	if(len){
		addr = BARB_SPIVRAM_DISPLAY + ((u32)y * BARB_SPI_ROW_BYTES) + (startByte - BARB_M74_SRAM_ROW_BYTES);
		BarbarianSpiWriteBytes(addr, &src[pos], len);
	}
}

static void BarbarianCleanReadBytes(u8 y, u8 startByte, u8 *dst, u8 len){
	u32 src = BARB_SPIVRAM_BG_CLEAN + ((u32)y * BARB_FB_ROW_BYTES) + startByte;
	BarbarianSpiReadBytes(src, dst, len);
}

static void BarbarianRestoreCleanSpan(u8 y, u8 x0, u8 x1){
	u8 startByte;
	u8 bytes;

	if(y >= BARB_VIEW_H || x0 >= x1)
		return;
	x0 &= 0xFEU;
	x1 = (u8)((x1 + 1U) & 0xFEU);
	if(x1 > BARB_VIEW_W)
		x1 = BARB_VIEW_W;
	if(x0 >= x1)
		return;

	startByte = x0 >> 1;
	bytes = (u8)((x1 - x0) >> 1);
#if BARB_DEBUG_SPI_STATS
	barbStatMode = BARB_STAT_RESTORE;
#endif
	BarbarianCleanReadBytes(y, startByte, barbLineBuf, bytes);
	BarbarianActiveWriteBytes(y, startByte, barbLineBuf, bytes);
#if BARB_DEBUG_SPI_STATS
	barbStatMode = BARB_STAT_NONE;
#endif
}

#if BARB_DEBUG_WALK_SPRITE && BARB_RESTORE_SKIP_REDRAW_SPANS
static u8 BarbarianFindNextCoveringCurrentSpan(u8 y, u8 x0, u8 x1, BarbDirtySpan *best){
	u8 i;
	u8 found = 0U;
	u8 bestX0 = 255U;

	for(i = 0U; i < barbCurrentSpanCount; i++){
		BarbDirtySpan *c = &barbCurrentSpan[i];
		if(c->y != y)
			continue;
		if(c->x1 <= x0 || c->x0 >= x1)
			continue;

		/* Select the leftmost current span which still intersects the remaining
		 * old dirty span. This avoids fixed-size split arrays and handles any
		 * number of current sprites safely. */
		if(!found || c->x0 < bestX0){
			*best = *c;
			bestX0 = c->x0;
			found = 1U;
		}
	}

	return found;
}

static void BarbarianRestoreDirtySpanSkippingCurrent(u8 y, u8 x0, u8 x1){
	BarbDirtySpan c;
	u8 cursor;
	u8 limit;
	u8 guard = 0U;

	if(x0 >= x1)
		return;

	/* Match BarbarianRestoreCleanSpan() alignment so subtraction and restore
	 * use the exact same byte ranges. */
	x0 &= 0xFEU;
	x1 = (u8)((x1 + 1U) & 0xFEU);
	if(x1 > BARB_VIEW_W)
		x1 = BARB_VIEW_W;
	if(x0 >= x1)
		return;

	cursor = x0;
	while(cursor < x1 && guard++ < BARB_MAX_DIRTY_SPANS){
		if(!BarbarianFindNextCoveringCurrentSpan(y, cursor, x1, &c)){
			BarbarianRestoreCleanSpan(y, cursor, x1);
			return;
		}

		if(c.x0 > cursor){
			limit = c.x0;
			if(limit > x1)
				limit = x1;
			BarbarianRestoreCleanSpan(y, cursor, limit);
		}

		if(c.x1 > cursor)
			cursor = c.x1;
		else
			cursor = (u8)(cursor + 2U);
	}
}
#endif

static void BarbarianRestoreActiveDirty(void){
#if BARB_DEBUG_WALK_SPRITE
	u8 i;

	for(i = 0U; i < barbDirtySpanCount; i++){
		u8 y = barbDirtySpan[i].y;
#if BARB_RESTORE_SKIP_REDRAW_SPANS
		BarbarianRestoreDirtySpanSkippingCurrent(y, barbDirtySpan[i].x0, barbDirtySpan[i].x1);
#else
		BarbarianRestoreCleanSpan(y, barbDirtySpan[i].x0, barbDirtySpan[i].x1);
#endif
	}
	barbDirtySpanCount = 0U;

#else
	BarbDirtyList *dl = &barbDirty[0];
	u8 i;
	u8 y;

	for(i = 0U; i < dl->count; i++){
		BarbRect *r = &dl->rect[i];
		u8 bytes = r->w >> 1;
		for(y = 0U; y < r->h; y++){
			u8 sy = r->y + y;
			u32 src = BARB_SPIVRAM_BG_CLEAN + ((u32)sy * BARB_FB_ROW_BYTES) + (r->x >> 1);
			BarbarianSpiReadBytes(src, barbLineBuf, bytes);
			BarbarianActiveWriteBytes(sy, (u8)(r->x >> 1), barbLineBuf, bytes);
		}
	}
	dl->count = 0U;
#endif
}

/* Original Amiga counter: 450 tenths, one decrement per seven PAL fields.
 * Keep whole units for bonus conversion; the fraction belongs to rollback state.
 * The comparison uses a bounded modular age to cross the signed clock boundary. */
static void BarbarianRoundClockStep(BarbarianState *g){
    if((s16)((u16)g->temps-(u16)g->chrono)<7)return;
    g->chrono=g->temps;
    if(g->chronoPart)g->chronoPart--;
    else if(g->chronometre>0){g->chronometre--;g->chronoPart=9;}
}

static void BarbarianSetOriginalDefaults(BarbarianState *g){
	BarbarianMemClear((u8*)g, (u16)sizeof(BarbarianState));

	g->temps = 0;
	g->reftemps = 1;
	g->reftempsB = 1;
	g->chrono = 1;
	g->ySPRt = 111;
	g->xSPRt = 3;
	g->attenteA = 1;
	g->attenteB = 1;

	g->GOTOU = 100;
	g->joueurA = 0;
	g->joueurB = 0;
	g->xA = 0;
	g->xB = 37;
	g->yAttA = 17;
	g->xAttA = 15;
	g->yAttB = 17;
	g->xAttB = 27;
	g->yFA = 15;
	g->yFB = 15;
	g->yTA = 16;
	g->yTB = 16;
	g->yMA = 18;
	g->yMB = 18;
	g->yGA = 20;
	g->yGB = 20;
	g->xFA = g->xA + 4;
	g->xTA = g->xA + 4;
	g->xMA = g->xA + 4;
	g->xGA = g->xA + 4;
	g->xFB = g->xB;
	g->xTB = g->xB;
	g->xMB = g->xB;
	g->xGB = g->xB;
	g->sens = 6;
	g->decapiteA = 1;
	g->decapiteB = 1;
	g->vieA = 12;
	g->vieB = 12;
	g->entree = 1;
	g->xGNOME = 1;
	g->numerotete = 1;
	g->numerognome = 1;
	g->tempsfini = 0;
	g->gnometire = 1;
	g->jeu = 1;
	g->decorS = 2;
	g->IA = 4;
	g->continuer = 1;
	g->lancerfin = 1;
	g->randSeed = 1U;

	g->chronometre = 45;
	g->chronoPart = 0;

	/* Original startup mode: demo, decor 2, IA 4. */
	g->partie = 1;
	g->decorS = 2;
	g->IA = 4;
	g->sorcier = 0;
	g->marianna = 0;
	g->demo = 1;
}

static u16 BarbarianPadFromJoy(u16 joy){
	/* SNES directional bits 4..7 map directly to game bits 0..3. */
	u16 p = (joy >> 4) & 15;
	if(joy & (BTN_A | BTN_B | BTN_X | BTN_Y))
		p |= BARB_PAD_ATTACK;
	if(joy & BTN_START)
		p |= BARB_PAD_START;
	if(joy & BTN_SELECT)
		p |= BARB_PAD_SELECT;

	return p;
}

/* Physical input produces only coordinates 6..8. Preserve the original
 * direction numbering, including player A's unusual mirrored diagonals. */
static const u8 barbPadDirections[2][9] PROGMEM={
    {1,8,3,4,5,6,7,2,9}, {3,8,1,4,5,6,9,2,7}
};
static u8 BarbarianPadCoordinates(u16 pad,s8 *x,s8 *y){
    *x=7+!!(pad&BARB_PAD_RIGHT)-!!(pad&BARB_PAD_LEFT);
    *y=7+!!(pad&BARB_PAD_DOWN)-!!(pad&BARB_PAD_UP);
    return (*y-6)*3+*x-6;
}
static BARB_NOINLINE void BarbarianPollPlayerA(BarbarianState *g,u16 pad){
    g->x1=g->y1=7;g->levier1=5;
    if(g->demo==0){
        u8 cell=BarbarianPadCoordinates(pad,&g->x1,&g->y1);
        g->attaqueA=!!(pad&BARB_PAD_ATTACK);
        if(g->sens==6||g->sens==9)
            g->levier1=pgm_read_byte(&barbPadDirections[g->sens==9][cell]);
    }
}
static BARB_NOINLINE void BarbarianPollPlayerB(BarbarianState *g,u16 pad){
    g->x2=g->y2=7;g->levier2=5;
    if(g->partie==2){
        u8 cell=BarbarianPadCoordinates(pad,&g->x2,&g->y2);
        g->attaqueB=!!(pad&BARB_PAD_ATTACK);
        if(g->sens==6||g->sens==9)
            g->levier2=cell+1;
    }
}

static u16 BarbarianRand(BarbarianState *g){
	u16 x = g->randSeed;

	if(x == 0U)
		x = 1U;
	x ^= (u16)(x << 7);
	x ^= (u16)(x >> 9);
	x ^= (u16)(x << 8);
	g->randSeed = x;
	return (u16)(x & 0x7FFFU);
}

#include "barbarian_movement.inc"
#include "barbarian_sound_sequences.inc"
#include "barbarian_scoring.inc"
#include "barbarian_boxes.inc"
#include "barbarian_contacts.inc"
#include "barbarian_jump.inc"
#include "barbarian_timeline.inc"
#include "barbarian_crouch.inc"
#include "barbarian_ai.inc"
#include "barbarian_ending.inc"

static BARB_NOINLINE void BarbarianLogicPreA(BarbarianState *g){
	BarbarianLogicContext ctx = {g->temps, g->reftemps, g->reftempsB, g->GOTOU};
#define GOTOU ctx.jump
#define temps ctx.time
#define reftemps ctx.refA
#define reftempsB ctx.refB
#include "barbarian_logic_macros_begin.inc"
#include "barbarian_logic_pre_a.inc"
#include "barbarian_logic_macros_end.inc"
	g->GOTOU = ctx.jump;
	g->temps = ctx.time;
	g->reftemps = ctx.refA;
	g->reftempsB = ctx.refB;
}

static BARB_NOINLINE void BarbarianLogicPostAPreB(BarbarianState *g){
	BarbarianLogicContext ctx = {g->temps, g->reftemps, g->reftempsB, g->GOTOU};
#define GOTOU ctx.jump
#define temps ctx.time
#define reftemps ctx.refA
#define reftempsB ctx.refB
#include "barbarian_logic_macros_begin.inc"
#include "barbarian_logic_post_a_pre_b.inc"
#include "barbarian_logic_macros_end.inc"
	g->GOTOU = ctx.jump;
	g->temps = ctx.time;
	g->reftemps = ctx.refA;
	g->reftempsB = ctx.refB;
}

static BARB_NOINLINE void BarbarianLogicPostB(BarbarianState *g){
	BarbarianLogicContext ctx = {g->temps, g->reftemps, g->reftempsB, g->GOTOU};
#define GOTOU ctx.jump
#define temps ctx.time
#define reftemps ctx.refA
#define reftempsB ctx.refB
#include "barbarian_logic_macros_begin.inc"
#include "barbarian_logic_post_b.inc"
#include "barbarian_logic_macros_end.inc"
	g->GOTOU = ctx.jump;
	g->temps = ctx.time;
	g->reftemps = ctx.refA;
	g->reftempsB = ctx.refB;
}

static BARB_NOINLINE void BarbarianRunOriginalLogic(BarbarianState *g, const BarbarianInput *in){
	for(;;){
	BarbarianLogicPreA(g);
	if(g->GOTOU==35){g->GOTOU=0;continue;}

	if(g->GOTOU == 22)
		g->GOTOU = 0;
	if(g->GOTOU == 0)
		BarbarianPollPlayerA(g, in->p1);

	BarbarianLogicPostAPreB(g);
	if(g->GOTOU==35){g->GOTOU=0;continue;}

	if(g->GOTOU == 21)
		g->GOTOU = 0;
	if(g->GOTOU == 0)
		BarbarianPollPlayerB(g, in->p2);

	BarbarianLogicPostB(g);
	break;
	}
}


static u8 BarbarianIsDeadOrDecap(s8 j){
	return (u8)(j == 78 || j == 79 || j == 80 || j == 81);
}

static u8 BarbarianIsDecapHead(s8 j){
	return (u8)(j == 80 || j == 81);
}

#include "barbarian_head.inc"

static BARB_NOINLINE void BarbarianPostDisplayLogic(BarbarianState *g){
	/* Original PASSAGE DU GNOME block. It sat immediately before display,
	 * but mutates animation frame, xGNOME, reftemps, and GOTOU. */
	if(g->GOTOU == 12)
		g->GOTOU = 0;

	if(g->gnome == 1){
		g->numerognome = 4;
        /* Once this source block takes a GOTO, all later tests are gated
         * off. Keep that ordered behavior without rereading GOTOU each time. */
        if(g->GOTOU == 0){
            if(g->temps > g->reftemps + 6)g->numerognome=1;
            if(g->temps > g->reftemps + 12)g->numerognome=2;
            if(g->temps > g->reftemps + 18)g->numerognome=3;
            if(g->temps > g->reftemps + 24){
                g->reftemps=g->temps;g->GOTOU=31;
            }else if(g->temps > g->reftemps + 19){
                g->GOTOU=31;
            }else if(g->temps > g->reftemps + 18){
                g->xGNOME++;g->GOTOU=31;
            }else if(g->temps > g->reftemps + 7){
                g->GOTOU=31;
            }else if(g->temps > g->reftemps + 6){
                g->xGNOME++;g->GOTOU=31;
            }
        }
	}

	/* affichage label */
	if(g->GOTOU == 31)
		g->GOTOU = 0;

	if(g->GOTOU == 0 && g->transition == 1){
		if(g->temps > g->reftemps + 60){
			g->transition = 0;
			g->transitionfinie = 1;
		}
	}

	if(g->GOTOU == 0){
		if(BarbarianIsDeadOrDecap(g->joueurA) || BarbarianIsDeadOrDecap(g->joueurB))
			g->GOTOU = 13;
	}

	if(g->GOTOU == 0){
		BarbarianRoundClockStep(g);
		if((g->chronometre == 0 && g->chronoPart == 0) || g->chronometre < 0 || g->chronometre > 45){
			g->chronometre = 0;g->chronoPart = 0;
			if(g->partie == 2){
				g->sortieA = 1;
				g->sortieB = 1;
				g->tempsfini = 1;
				g->Aoccupe = 0;
				g->Boccupe = 0;
			}
		}
	}

	/* affichetemps label */
	if(g->GOTOU == 13)
		g->GOTOU = 0;

	if(g->GOTOU == 0){
		if(g->scoreA > 99999)
			g->scoreA = 0;
		if(g->scoreB > 99999)
			g->scoreB = 0;
	}

	/* taches de sang labels: display-only skips that still affect flow. */
	if(g->GOTOU == 0 && g->sangA == 0)
		g->GOTOU = 15;
	if(g->GOTOU == 15)
		g->GOTOU = 0;
	if(g->GOTOU == 0 && g->sangB == 0)
		g->GOTOU = 11;
	if(g->GOTOU == 11)
		g->GOTOU = 0;

	/* The authoritative source selects serpent art from reaction poses.
	 * It does not expire serpent flags on a separate SDL-style timer. */

	/* serpent2 label */
	if(g->GOTOU == 10)
		g->GOTOU = 0;

	/* tete2 label */
	if(g->GOTOU == 17)
		g->GOTOU = 0;

	/* Head/gnome football side effects. */
	if(g->GOTOU == 0 && g->gnome == 1){
		if(g->GOTOU == 0){
			if(g->joueurA == 78 || g->joueurB == 78 || g->joueurA == 79 || g->joueurB == 79)
				g->GOTOU = 14;
		}

		if(g->GOTOU == 0 && g->football == 1)
			g->GOTOU = 18;

		if(g->GOTOU == 0 && g->xGNOME < 35 && ((s16)g->xGNOME * 8) > g->xSPRt - 16){
			g->football = 1;
			g->reftempsB = g->temps;
		}

		if(g->GOTOU == 0)
			g->GOTOU = 19;

		/* gnometapetete label */
		if(g->GOTOU == 18)
			g->GOTOU = 0;

		BarbarianHeadFootball(g);

		/* afficheteombre label */
		if(g->GOTOU == 19)
			g->GOTOU = 0;

		/* Choosing/drawing the head is render-only here. The original then forced
		 * the flow into gnome2, so keep that label transition. */
		g->GOTOU = 14;
	}

	if(g->GOTOU == 0){
		if(BarbarianIsDecapHead(g->joueurA) || BarbarianIsDecapHead(g->joueurB)){
			g->xSPRt = (g->xSPRt - 1) * 8;
			g->ySPRt += 7;
		}
	}

	/* gnome2 label */
	if(g->GOTOU == 14)
		g->GOTOU = 0;

	if(g->GOTOU == 0 && g->gnome == 1){
		if(g->xGNOME > 39){
			if(BarbarianIsDecapHead(g->joueurB) || g->joueurB == 78 || g->joueurB == 79){
				if(g->partie == 2)
					g->bonusA = 1;
				if(g->partie == 1){
					if(g->xB >= 39){
						g->sortieA = 1;
						g->Aoccupe = 0;
					}
				}
			}

			if(BarbarianIsDecapHead(g->joueurA) || g->joueurA == 78 || g->joueurA == 79){
				if(g->partie == 2)
					g->bonusB = 1;
				if(g->partie == 1){
					if(g->xA >= 39){
						g->sortieB = 1;
						g->Boccupe = 0;
					}
				}
			}
		}

		/* cadavre tire par le gnome */
		if(g->joueurA == 80 || g->joueurA == 78){
			if(g->xGNOME > g->xA + 5){
				g->gnometire = 0;
				g->xA++;
			}
		}
		if(g->joueurA == 81 || g->joueurA == 79){
			if(g->xGNOME > g->xA + 4){
				g->gnometire = 0;
				g->xA++;
			}
		}

		if(g->joueurB == 80 || g->joueurB == 78){
			if(g->xGNOME > g->xB + 4){
				g->gnometire = 0;
				g->xB++;
			}
		}
		if(g->joueurB == 81 || g->joueurB == 79){
			if(g->xGNOME > g->xB + 4){
				g->gnometire = 0;
				g->xB++;
			}
		}
	}

	/* boulefeu label */
	if(g->GOTOU == 9)
		g->GOTOU = 0;

	if(g->arret == 1){
		if(g->jeu == 1 && g->temps > 30){
			((void)0);
			g->scoreA = 0;
			g->scoreB = 0;

			if(g->GOTOU == 0 && g->demo == 1){
				g->partie = 1;
				g->decorS = 2;
				g->IA = 0;
				g->sorcier = 0;
				g->marianna = 0;
				g->demo = 0;
				g->GOTOU = 8;
			}
			if(g->GOTOU == 0 && g->partie == 1){
				g->partie = 2;
				g->decorS = 2;
				g->IA = 0;
				g->sorcier = 0;
				g->marianna = 0;
				g->chronometre = 45;
	g->chronoPart = 0;
				g->GOTOU = 8;
			}
			if(g->GOTOU == 0 && g->partie == 2){
				g->partie = 1;
				g->decorS = 2;
				g->IA = 4;
				g->sorcier = 0;
				g->marianna = 0;
				g->demo = 1;
				g->GOTOU = 8;
			}
		}

		if(g->jeu == 2 || g->jeu == 0){
			g->scoreA = 0;
			g->scoreB = 0;
			g->partie = 1;
			g->decorS = 2;
			g->IA = 0;
			g->sorcier = 0;
			g->marianna = 0;
			g->jeu = 1;
			g->GOTOU = 36;
		}
	}
}


static void BarbarianSdLoadSector(void){
	u16 i;

	/* workBuf is shared with the decoded sprite cache. Any SD-sector fill
	 * invalidates that cache before the first byte is overwritten. */
	barbSpriteCacheId = 0xFFU;
	barbSpriteCacheLength = 0U;
	sdCardCueSectorAddress(sdSector);
	for(i = 0U; i < 512U; i++)
		workBuf[i] = sdCardGetChar();
	sdCardStopTransmission();
	sdCacheValid = 1U;
}

static void BarbarianSdStart(u32 pos){
	sdSector = barbUzeFirstSector + (pos >> 9);
	sdBytePos = (u16)(pos & 0x1FFUL);
	sdCacheValid = 0U;
}

static u8 BarbarianSdReadU8(void){
	if(sdBytePos >= 512U){
		sdSector++;
		sdBytePos = 0U;
		sdCacheValid = 0U;
	}

	if(!sdCacheValid)
		BarbarianSdLoadSector();

	return workBuf[sdBytePos++];
}

static u8 BarbarianDecorToBg(u8 decor){
	switch(decor){
		case 1: return BG_PLAINE;
		case 2: return BG_FOREST;
		case 3: return BG_THRONE;
		case 4: return BG_ARENA;
		default: return BG_FOREST;
	}
}

static u8 BarbarianVideoDisableForBulkSpi(void){
	u8 wasEnabled = (u8)(m74_config & M74_CFG_ENABLE);

	m74_config &= (u8)(~M74_CFG_ENABLE);
	return wasEnabled;
}

static void BarbarianVideoRestoreAfterBulkSpi(u8 wasEnabled){
	if(wasEnabled){
		/* Re-enable on a clean frame boundary so Mode 748 doesn't resume
		 * while user code is still touching the shared SPI bus. */
		WaitVsync(1);
		m74_config |= M74_CFG_ENABLE;
	}
}


static void BarbarianFillM748TestPattern(void){
	u16 y;
	u8 i;
	u8 v;
	u32 spiDisplay = BARB_SPIVRAM_DISPLAY;

	for(y = 0U; y < BARB_M74_SCAN_H; y++){
		if(y < BARB_VIEW_H){
			v = (u8)(((y >> 3) & 0x0FU) * 0x11U);

			if((y >> 3) < BARB_M74_ALLOC_ROWS){
				for(i = 0U; i < BARB_M74_SRAM_ROW_BYTES; i++)
					vramrow[y >> 3].data[((u16)(y & 7U) * BARB_M74_SRAM_ROW_BYTES) + i] = (u8)(v ^ (i & 1U ? 0x0FU : 0xF0U));
			}

			SpiRamSeqWriteStart(BARB_SPIVRAM_DISPLAY / 65536UL, (u16)(spiDisplay & 0xFFFFUL));
			for(i = 0U; i < BARB_SPI_ROW_BYTES; i++)
				SpiRamSeqWriteU8((u8)(v + i));
			SpiRamSeqWriteEnd();
		}else{
			if((y >> 3) < BARB_M74_ALLOC_ROWS){
				for(i = 0U; i < BARB_M74_SRAM_ROW_BYTES; i++)
					vramrow[y >> 3].data[((u16)(y & 7U) * BARB_M74_SRAM_ROW_BYTES) + i] = 0U;
			}

			SpiRamSeqWriteStart(BARB_SPIVRAM_DISPLAY / 65536UL, (u16)(spiDisplay & 0xFFFFUL));
			for(i = 0U; i < BARB_SPI_ROW_BYTES; i++)
				SpiRamSeqWriteU8(0U);
			SpiRamSeqWriteEnd();
		}

		spiDisplay += BARB_SPI_ROW_BYTES;
	}
}

#if BARB_M748_FULL_DEMO_TEST
static void BarbarianVideoDemoOnlyInit(void){
	u8 i;
	u16 y;
	u8 v;
	u8 *pal = (u8*)(m74_paddr);

	m74_config = 0U;

	/* Match the known-good Mode 748 row-mode-4 demo as closely as
	 * possible: 27 row blocks, 216 render lines, no SD asset reads, and
	 * a full 84-byte SPI segment for every scanline. */
	sdCardInitNoBuffer();
	SpiRamInit();

	SetRenderingParameters(24U, 216U);
	m74_rows = (u16)(&rowsel[0]);
	m74_vaddr = (u16)(&vramrow_offs[0]);

	for(i = 0U; i < 16U; i++)
		pal[i] = pgm_read_byte(&res_pal[i]);

	for(y = 0U; y < 216U; y++){
		v = (u8)(((y >> 3) & 0x0FU) * 0x11U);
		for(i = 0U; i < 12U; i++)
			vramrow[y >> 3].data[((u16)(y & 7U) * 12U) + i] = (u8)(v ^ (i & 1U ? 0x0FU : 0xF0U));
	}

	for(i = 0U; i < 27U; i++)
		vramrow[i].config = 4U;

	SpiRamSeqWriteStart(M74_M4_BASE / 65536UL, M74_M4_BASE & 0xFFFFU);
	for(y = 0U; y < 216U; y++){
		v = (u8)(((y >> 3) & 0x0FU) * 0x11U);
		for(i = 0U; i < 84U; i++)
			SpiRamSeqWriteU8((u8)(v + i));
	}
	SpiRamSeqWriteEnd();

	m74_config |= M74_CFG_ENABLE;
}
#endif

static void BarbarianVideoInit(void){
	u8 i;
	u8 j;

	m74_config = 0U;
	m74_m4_addr = BARB_SPIVRAM_DISPLAY;

	/* SD and SPI RAM share the SPI bus. Initialize SD first to put the card
	 * into a sane state, then initialize SPI RAM, matching the sdBase demo.
	 * The UZE file name is intentionally 8.3-friendly: BARBARIA.UZE. */
	sdCardInitNoBuffer();
	SpiRamInit();
	barbUzeFirstSector = sdCardFindFileFirstSectorFlash(&barbUzeFilename[0]);
	sdCacheValid = 0U;

	/* Render fewer scanlines than the full 216-line demo now that the
	 * 192x120 backend is stable. Defaults are 48,144 so the 120-line
	 * playfield has a little blank tail. Override from make if needed. */
	SetRenderingParameters((u8)BARB_M748_RENDER_START, (u8)BARB_M748_RENDER_LINES);
	m74_rows = (u16)(&rowsel[0]);
	m74_vaddr = (u16)(&vramrow_offs[0]);

	for(j = 0U; j < BARB_M74_ALLOC_ROWS; j++){
		vramrow[j].config = 4U;
		for(i = 0U; i < 96U; i++)
			vramrow[j].data[i] = 0U;
	}

	LoadPalette(res_pal);

#if BARB_M748_TEST_PATTERN
	BarbarianFillM748TestPattern();
#else
	/* Build the first valid frame before enabling Mode 748.
	 * If the 8.3 UZE file lookup fails, leave a visible pattern instead
	 * of a black screen; that means BARBARIA.UZE is missing from SD. */
	if(barbUzeFirstSector == 0UL)
		BarbarianFillM748TestPattern();
	else
		LoadBG(2U);
#endif
	BarbarianLoadSpritesToSpi();
	BarbarianAudioLoad();
	m74_config |= M74_CFG_ENABLE;
}

void BarbarianInit(BarbarianState *g){
	BarbarianSetOriginalDefaults(g);
	BarbarianMixHaltChannel(-1);
	nextSprite = 0;
}

void BarbarianReadInput(BarbarianInput *in){
	in->p1 = BarbarianPadFromJoy(ReadJoypad(0));
	in->p2 = BarbarianPadFromJoy(ReadJoypad(1));
}


#if BARB_DEBUG_FRAME_VSYNC_COUNTER
static const u8 barbDigit3x5[10][5] PROGMEM = {
	{0x07U, 0x05U, 0x05U, 0x05U, 0x07U},
	{0x02U, 0x06U, 0x02U, 0x02U, 0x07U},
	{0x07U, 0x01U, 0x07U, 0x04U, 0x07U},
	{0x07U, 0x01U, 0x07U, 0x01U, 0x07U},
	{0x05U, 0x05U, 0x07U, 0x01U, 0x01U},
	{0x07U, 0x04U, 0x07U, 0x01U, 0x07U},
	{0x07U, 0x04U, 0x07U, 0x05U, 0x07U},
	{0x07U, 0x01U, 0x01U, 0x01U, 0x01U},
	{0x07U, 0x05U, 0x07U, 0x05U, 0x07U},
	{0x07U, 0x05U, 0x07U, 0x01U, 0x07U}
};

static void BarbarianDebugPutSramPixel(u8 x, u8 y, u8 c){
	u8 *p;

	if(x >= 24U || y >= BARB_VIEW_H)
		return;
	if((y >> 3) >= BARB_M74_ALLOC_ROWS)
		return;

	p = &vramrow[y >> 3].data[((u16)(y & 7U) * BARB_M74_SRAM_ROW_BYTES) + (x >> 1)];
	if(x & 1U)
		*p = (u8)((*p & 0xF0U) | (c & 0x0FU));
	else
		*p = (u8)((*p & 0x0FU) | (u8)(c << 4));
}

static void BarbarianDebugClearVsyncDigits(void){
	u8 x;
	u8 y;

	for(y = 0U; y < 47U; y++){
		for(x = 0U; x < 24U; x++)
			BarbarianDebugPutSramPixel(x, y, 0U);
	}
}

static void BarbarianDebugDrawDigit(u8 x, u8 y, u8 d, u8 c){
	u8 yy;
	u8 bits;
	u8 xx;

	if(d > 9U)
		d = 9U;
	for(yy = 0U; yy < 5U; yy++){
		bits = pgm_read_byte(&barbDigit3x5[d][yy]);
		for(xx = 0U; xx < 3U; xx++){
			if(bits & (u8)(1U << (2U - xx)))
				BarbarianDebugPutSramPixel((u8)(x + xx), (u8)(y + yy), c);
		}
	}
}

static void BarbarianDebugDrawNumber3(u8 x, u8 y, u16 v, u8 c){
	if(v > 999U)
		v = 999U;
	BarbarianDebugDrawDigit(x, y, (u8)(v / 100U), c);
	BarbarianDebugDrawDigit((u8)(x + 4U), y, (u8)((v / 10U) % 10U), c);
	BarbarianDebugDrawDigit((u8)(x + 8U), y, (u8)(v % 10U), c);
}

static void BarbarianDebugDrawVsyncCounter(u8 v){
	if(v > 9U)
		v = 9U;
	BarbarianDebugClearVsyncDigits();
	BarbarianDebugDrawDigit(0U, 0U, v, 15U);
#if BARB_DEBUG_SPI_STATS
	/* Rows: R ops/R bytes/16, D ops/D bytes/16, S ops/S bytes/16.
	 * Each value is 3 digits: left at x=0, right at x=13. */
	BarbarianDebugDrawNumber3(0U, 7U, barbStatRestoreOps, 15U);
	BarbarianDebugDrawNumber3(13U, 7U, (u16)(barbStatRestoreBytes >> 4), 15U);
	BarbarianDebugDrawNumber3(0U, 14U, barbStatDrawOps, 15U);
	BarbarianDebugDrawNumber3(13U, 14U, (u16)(barbStatDrawBytes >> 4), 15U);
	BarbarianDebugDrawNumber3(0U, 21U, barbStatSpriteOps, 15U);
	BarbarianDebugDrawNumber3(13U, 21U, (u16)(barbStatSpriteBytes >> 4), 15U);
	BarbarianDebugDrawNumber3(0U, 28U, barbStatAudioOps, 15U);
	BarbarianDebugDrawNumber3(13U, 28U, (u16)(barbStatAudioBytes >> 4), 15U);
#endif
}
#else
static void BarbarianDebugDrawVsyncCounter(u8 v){
	(void)v;
}
#endif

static u8 BarbarianDebugBgCycle(BarbarianInput *in){
#if BARB_DEBUG_BG_CYCLE
	static u8 bgIndex = 1U; /* startup decorS=2 -> forest */
	static u16 lastP1 = 0U;
	static u16 lastP2 = 0U;
	static u16 autoTimer = 0U;
	static const u8 decorByIndex[4] PROGMEM = { 1U, 2U, 3U, 4U };
	u16 p1Down = (u16)(in->p1 & (u16)(~lastP1));
	u16 p2Down = (u16)(in->p2 & (u16)(~lastP2));
	u8 changed = 0U;

	lastP1 = in->p1;
	lastP2 = in->p2;

	if(p1Down & BARB_PAD_SELECT){
		bgIndex++;
		bgIndex &= 3U;
		autoTimer = 0U;
		changed = 1U;
	}
	if(p2Down & BARB_PAD_SELECT){
		bgIndex--;
		bgIndex &= 3U;
		autoTimer = 0U;
		changed = 1U;
	}

#if (BARB_DEBUG_BG_AUTO_FRAMES != 0)
	if(!changed){
		autoTimer++;
		if(autoTimer >= (u16)BARB_DEBUG_BG_AUTO_FRAMES){
			autoTimer = 0U;
			bgIndex++;
			bgIndex &= 3U;
			changed = 1U;
		}
	}
#endif

	if(changed){
		barb.decorS = (s8)pgm_read_byte(&decorByIndex[bgIndex]);
		LoadBG((u8)barb.decorS);
		in->p1 &= (u16)(~BARB_PAD_SELECT);
		in->p2 &= (u16)(~BARB_PAD_SELECT);
	}

	return changed;
#else
	(void)in;
	return 0U;
#endif
}

BARB_NOINLINE void BarbarianTick(BarbarianState *g, const BarbarianInput *in){
	g->frame++;

	/* Original permanent keyboard section. */
	g->version = 0;
	g->arret = 0;
	if(in->p1 & BARB_PAD_START)
		g->arret = 1;
	if(in->p1 & BARB_PAD_SELECT)
		g->version = 1;

	/* GOTOU 100: 30 seconds idle at the 50 Hz simulation rate. */
	if(g->GOTOU == 100){
		g->temps++;
		if(g->temps >= 1500 || g->arret){
			g->temps = 0;
			g->GOTOU = 8;
		}
	}

	/* Scene loading; the shared sprite bank was staged into SPI RAM at boot. */
	if(g->GOTOU == 8){
		LoadBG((u8)g->decorS);
		g->GOTOU = 16;
	}

	/* Source InitVariables: preserve assignment order and retained fields. */
	if(g->GOTOU == 16){
		g->GOTOU = 0;
		BarbarianResetRound(g);
	}

	BarbarianRunOriginalLogic(g, in);
	BarbarianPostDisplayLogic(g);
}



static void BarbarianLoadSpritesToSpi(void){
#if BARB_DEBUG_SPI_SPRITE_SOURCE && !BARB_DEBUG_FLASH_SPRITE_SOURCE
	u8 wasEnabled;
	u16 remaining = BARB_SPR_DATA_SIZE;
	u32 dst = BARB_SPIVRAM_SPRITES;

	if(barbUzeFirstSector == 0UL)
		return;

	wasEnabled = BarbarianVideoDisableForBulkSpi();
	barbBulkSpi = 1U;
	BarbarianSpiFrameBudgetReset();
	BarbarianSdStart(SDOFF_SPRITE_DATA);

	while(remaining){
		u8 i;
		u8 chunk = (remaining > BARB_FB_ROW_BYTES) ? BARB_FB_ROW_BYTES : (u8)remaining;
		for(i = 0U; i < chunk; i++)
			barbLineBuf[i] = BarbarianSdReadU8();
		BarbarianSpiWriteBytes(dst, barbLineBuf, chunk);
		dst += chunk;
		remaining -= chunk;
	}

	barbBulkSpi = 0U;
	BarbarianVideoRestoreAfterBulkSpi(wasEnabled);
#endif
}

static u8 BarbarianSpanPixel(const u8 *line, u8 sx){
	u8 b = line[sx >> 2];
	u8 sh = (u8)(6U - ((sx & 3U) << 1));
	return (u8)((b >> sh) & 3U);
}

static u8 BarbarianSpritePaletteIndex(u8 f, u8 code, u8 flags){
	u8 color;

	if(code == 0U)
		return 0U;
	color = pgm_read_byte(&barbSpritePalettes[f][code - 1U]);

	/* Imported fighter frames use palette slot 2 for the outfit/highlight.
	 * Keep skin and outline shared, but remap that stable slot for player B.
	 * BARB_PLAYER_B_COLOR_INDEX is configurable because stage palettes may be
	 * tuned later without repacking every fighter frame. */
	if((flags & BARB_SPRITE_PLAYER_B) && color == 2U)
		color = (u8)BARB_PLAYER_B_COLOR_INDEX;
	return color;
}

static u8 BarbarianEnsureSpriteCached(u8 f){
	u16 remain;
	u16 off;

	if(f >= BARB_SPR_COUNT)
		return 0U;
	remain = pgm_read_word(&barbSpriteBytes[f]);
	if(remain > BARB_SPRITE_CACHE_BYTES || remain > sizeof(workBuf))
		return 0U;
	if(barbSpriteCacheId == f && barbSpriteCacheLength == remain)
		return 1U;

	/* Do not leave a stale valid ID visible if a load is interrupted. */
	barbSpriteCacheId = 0xFFU;
	barbSpriteCacheLength = 0U;
	off = 0U;

#if BARB_DEBUG_FLASH_SPRITE_SOURCE
	{
		u16 srcOff = pgm_read_word(&barbSpriteOffsets[f]);
		while(remain){
			barbSpriteCache[off] = pgm_read_byte(&barbDebugSpriteFlashData[srcOff + off]);
			off++;
			remain--;
		}
	}
#else
	{
		u32 srcBase = BARB_SPIVRAM_SPRITES + (u32)pgm_read_word(&barbSpriteOffsets[f]);
#if BARB_DEBUG_SPI_STATS
		barbStatMode = BARB_STAT_SPRITE;
#endif
		while(remain){
			u8 chunk = (remain > BARB_FB_ROW_BYTES) ? BARB_FB_ROW_BYTES : (u8)remain;
			BarbarianSpiReadBytes(srcBase + off, &barbSpriteCache[off], chunk);
			off += chunk;
			remain -= chunk;
		}
#if BARB_DEBUG_SPI_STATS
		barbStatMode = BARB_STAT_NONE;
#endif
	}
#endif

	barbSpriteCacheId = f;
	barbSpriteCacheLength = pgm_read_word(&barbSpriteBytes[f]);
	return 1U;
}

static void BarbarianProcessSprite2bpp(s16 x, s16 y, u8 f, u8 flags, u8 draw){
	u16 rowOff;
	u8 w;
	u8 h;
	u8 sy;

	if(!BarbarianEnsureSpriteCached(f))
		return;

	w = pgm_read_byte(&sprite_widths[f]);
	h = pgm_read_byte(&sprite_heights[f]);
	rowOff = 0U;
	for(sy = 0U; sy < h; sy++){
		u8 spanX0 = barbSpriteCache[rowOff++];
		u8 spanX1 = barbSpriteCache[rowOff++];
		u8 rowBytes = 0U;
		const u8 *srcLine = &barbSpriteCache[rowOff];
		s16 dstY = y + (s16)sy;
		s16 rowX0;
		s16 rowX1;
		u8 startByte;
		u8 endByte;
		u8 bytes;
		u8 dx;

		if(spanX0 != 255U)
			rowBytes = (u8)(((spanX1 - spanX0) + 3U) >> 2);
		rowOff += rowBytes;

		if(spanX0 == 255U)
			continue;
		if(dstY < 0 || dstY >= (s16)BARB_VIEW_H)
			continue;

		if(flags & BARB_SPRITE_FLIP_X){
			rowX0 = x + (s16)(w - spanX1);
			rowX1 = x + (s16)(w - spanX0);
		}else{
			rowX0 = x + (s16)spanX0;
			rowX1 = x + (s16)spanX1;
		}

		if(rowX1 <= 0 || rowX0 >= (s16)BARB_VIEW_W)
			continue;
		if(rowX0 < 0)
			rowX0 = 0;
		if(rowX1 > (s16)BARB_VIEW_W)
			rowX1 = (s16)BARB_VIEW_W;
		if(rowX0 >= rowX1)
			continue;

		startByte = ((u8)rowX0) >> 1;
		endByte = (u8)((((u8)rowX1) + 1U) >> 1);
		bytes = endByte - startByte;

#if BARB_DEBUG_WALK_SPRITE
		if(!draw){
			BarbarianCurrentSpanAdd((u8)dstY, (u8)rowX0, (u8)rowX1);
			continue;
		}
#else
		(void)draw;
#endif

#if BARB_DEBUG_SPI_STATS
		barbStatMode = BARB_STAT_DRAW;
#endif
		BarbarianActiveReadBytes((u8)dstY, startByte, barbLineBuf, bytes);

		for(dx = 0U; dx < (u8)(rowX1 - rowX0); dx++){
			u8 screenX = (u8)rowX0 + dx;
			u8 srcX = (u8)(screenX - x);
			u8 rel;
			u8 px;

			if(flags & BARB_SPRITE_FLIP_X)
				srcX = (u8)(w - 1U - srcX);
			if(srcX < spanX0 || srcX >= spanX1)
				continue;
			px = BarbarianSpanPixel(srcLine, (u8)(srcX - spanX0));
			if(px){
				px = BarbarianSpritePaletteIndex(f, px, flags);
				rel = (u8)(screenX - ((u8)startByte << 1));
				if(rel & 1U)
					barbLineBuf[rel >> 1] = (u8)((barbLineBuf[rel >> 1] & 0xF0U) | px);
				else
					barbLineBuf[rel >> 1] = (u8)((barbLineBuf[rel >> 1] & 0x0FU) | (px << 4));
			}
		}

		BarbarianActiveWriteBytes((u8)dstY, startByte, barbLineBuf, bytes);
#if BARB_DEBUG_SPI_STATS
		barbStatMode = BARB_STAT_NONE;
#endif
#if BARB_DEBUG_WALK_SPRITE
		BarbarianDirtySpanAdd((u8)dstY, (u8)rowX0, (u8)rowX1);
#endif
	}
}

#if BARB_DEBUG_WALK_SPRITE
typedef struct{
	u8 x_min;
	u8 x_max;
	u8 y;
	u8 speed_shift;
	u8 frame_shift;
	u8 phase_add;
	u8 t_add;
} BarbDebugWalker;

static const BarbDebugWalker debugWalkers[2] PROGMEM = {
	/* Same ground line, separated horizontally. */
	{ 10U,  78U, (u8)(58U - BARB_BG_CROP_TOP), 1U, 3U, 0U,  0U},
	{108U, 160U, (u8)(58U - BARB_BG_CROP_TOP), 2U, 3U, 1U, 46U}
};

static u8 BarbarianDebugFrameToSprite(u8 phase){
	if(phase == 0U)
		return SPR_WALK1;
	if(phase == 1U)
		return SPR_WALK2;
	return SPR_WALK3;
}

static void BarbarianProcessDebugWalkSprites(const BarbarianState *g, u8 draw){
	u8 i;
	u16 animFrame = barbDebugAnimFrame;

	(void)g;
	for(i = 0U; i < (u8)(sizeof(debugWalkers) / sizeof(debugWalkers[0])); i++){
		BarbDebugWalker w;
		u8 span;
		u8 flags = 0U;
		u16 cycle;
		u16 t;
		s16 x;
		u8 phase;

		w.x_min = pgm_read_byte(&debugWalkers[i].x_min);
		w.x_max = pgm_read_byte(&debugWalkers[i].x_max);
		w.y = pgm_read_byte(&debugWalkers[i].y);
		w.speed_shift = pgm_read_byte(&debugWalkers[i].speed_shift);
		w.frame_shift = pgm_read_byte(&debugWalkers[i].frame_shift);
		w.phase_add = pgm_read_byte(&debugWalkers[i].phase_add);
		w.t_add = pgm_read_byte(&debugWalkers[i].t_add);

		span = (u8)(w.x_max - w.x_min);
		cycle = (u16)span << 1;
		t = (u16)(((animFrame >> w.speed_shift) + w.t_add) % cycle);
		phase = (u8)(((animFrame >> w.frame_shift) + w.phase_add) % 3U);

		if(t < span){
			x = (s16)(w.x_min + (u8)t);
		}else{
			x = (s16)(w.x_max - (u8)(t - span));
			flags = BARB_SPRITE_FLIP_X;
		}

		BarbarianProcessSprite2bpp(x, (s16)w.y, BarbarianDebugFrameToSprite(phase), flags, draw);
	}
}
#endif

void CleanupSprite(u8 s){
	(void)s;
}

void ResetSprites(void){
	while(nextSprite)
		CleanupSprite(--nextSprite);
}

void BlitSprite(s16 x, s16 y, u8 f, u8 p){
	BarbRect r;
	s16 drawX = x;
	s16 drawY = y;
	s16 x2;
	s16 y2;
	u8 w;
	u8 h;

	if(nextSprite >= BARB_NUM_SPRITES)
		return;
	if(f >= BARB_SPR_COUNT)
		return;

	w = pgm_read_byte(&sprite_widths[f]);
	h = pgm_read_byte(&sprite_heights[f]);
	x2 = x + (s16)w;
	y2 = y + (s16)h;
	if(x2 <= 0 || y2 <= 0 || x >= (s16)BARB_VIEW_W || y >= (s16)BARB_VIEW_H)
		return;

	/* Only visible sprites consume one of the small runtime sprite slots. */
	spr[nextSprite].x = drawX;
	spr[nextSprite].y = drawY;
	spr[nextSprite].f = f;
	spr[nextSprite].p = p;

	if(x < 0)
		x = 0;
	if(y < 0)
		y = 0;
	if(x2 > (s16)BARB_VIEW_W)
		x2 = (s16)BARB_VIEW_W;
	if(y2 > (s16)BARB_VIEW_H)
		y2 = (s16)BARB_VIEW_H;

	r.x = (u8)x;
	r.y = (u8)y;
	r.w = (u8)(x2 - x);
	r.h = (u8)(y2 - y);
	BarbarianDirtyAdd(0U, r);
	BarbarianProcessSprite2bpp(drawX, drawY, f, p, 1U);
	nextSprite++;
}

void LoadPalette(const unsigned char *p){
	u8 *pal = (u8*)(m74_paddr);
	u8 i;

	for(i = 0U; i < 16U; i++)
		pal[i] = pgm_read_byte(&p[i]);
}

static void LoadBgPalette(u8 bg){
	u8 *pal = (u8*)(m74_paddr);
	u8 i;

	for(i = 0U; i < 16U; i++)
		pal[i] = pgm_read_byte(&bg_palettes[bg][i]);
}

void LoadBG(u8 b){
#if BARB_NET
	if(barbNetSimulating){BarbarianNetworkScene(b);return;}
#endif
	u8 bg = BarbarianDecorToBg(b);
	u8 y;
	u8 i;
	u8 wasEnabled;
	u32 src = SDOFF_GFX_DATA + pgm_read_dword(&bg_offsets[bg]) + ((u32)BARB_BG_CROP_TOP * (u32)BARB_FB_ROW_BYTES);
	u32 spiDisplay = BARB_SPIVRAM_DISPLAY;
	u32 spiClean = BARB_SPIVRAM_BG_CLEAN;

	/* SD and SPI RAM share the same physical SPI bus used by Mode 748.
	 * Bulk scene loads must happen with rendering disabled. */
	wasEnabled = BarbarianVideoDisableForBulkSpi();
	barbBulkSpi = 1U;
	BarbarianSpiFrameBudgetReset();

	BarbarianDirtyClear();

	LoadBgPalette(bg);
	BarbarianSdStart(src);

	for(y = 0U; y < BARB_VIEW_H; y++){
		for(i = 0U; i < BARB_FB_ROW_BYTES; i++)
			barbLineBuf[i] = BarbarianSdReadU8();

		/* Active Mode 748 split display. */
		for(i = 0U; i < BARB_M74_SRAM_ROW_BYTES; i++)
			vramrow[y >> 3].data[((u16)(y & 7U) * BARB_M74_SRAM_ROW_BYTES) + i] = barbLineBuf[i];

		BarbarianSpiWriteBytes(spiDisplay, &barbLineBuf[BARB_M74_SRAM_ROW_BYTES], BARB_SPI_ROW_BYTES);

		/* Active-direct renderer only needs the clean restore copy. */
		BarbarianSpiWriteBytes(spiClean, barbLineBuf, BARB_FB_ROW_BYTES);

		spiDisplay += BARB_SPI_ROW_BYTES;
		spiClean += BARB_FB_ROW_BYTES;
	}

	/* Mode 748's row-mode scanout can still touch the full 216-line row
	 * address space even while SetRenderingParameters() is shortened. Keep
	 * the entire post-playfield tail valid: blank both the SRAM lead-in bytes
	 * and the SPI RAM segment for every line after the 192x120 BG. */
	for(y = BARB_VIEW_H; y < BARB_M74_SCAN_H; y++){
		/* BARB_M74_SCAN_H may be larger than the allocated SRAM row-strip
		 * table. Only clear SRAM rows which actually exist; the right-side SPI
		 * stream is always blanked for the full scan window so it cannot run
		 * into the clean BG / sprite banks. */
		if((y >> 3) < BARB_M74_ALLOC_ROWS){
			for(i = 0U; i < BARB_M74_SRAM_ROW_BYTES; i++)
				vramrow[y >> 3].data[((u16)(y & 7U) * BARB_M74_SRAM_ROW_BYTES) + i] = 0U;
		}

		for(i = 0U; i < BARB_SPI_ROW_BYTES; i++)
			barbLineBuf[i] = 0U;
		BarbarianSpiWriteBytes(spiDisplay, barbLineBuf, BARB_SPI_ROW_BYTES);
		spiDisplay += BARB_SPI_ROW_BYTES;
	}

	barbBulkSpi = 0U;
	BarbarianVideoRestoreAfterBulkSpi(wasEnabled);
}

void BarbarianAudioVsync(void){
	BarbarianAudioServiceEarly();
}


#if !BARB_DEBUG_WALK_SPRITE
static u8 BarbarianMapOriginalSprite(s8 f){
	switch(f){
		case 1: return SPR_IDLE1;
		case 2: return SPR_IDLE2;
		case 3: return SPR_IDLE3;
		case 4: return SPR_WALK1;
		case 5: return SPR_WALK2;
		case 6: return SPR_WALK3;
		case 7: return SPR_JUMP1;
		case 8: return SPR_JUMP2;
		case 9: return SPR_CROUCH1;
		case 10: return SPR_CROUCH2;
		case 11: return SPR_ROLL1;
		case 12: return SPR_ROLL2;
		case 13: return SPR_ROLL3;
		case 14: return SPR_ROLL2;
		case 15: return SPR_ROLL5;
		case 16: return SPR_ROLL1;
		case 17: return SPR_GUARD_HI;
		case 18: return SPR_GUARD_MID;
		case 19: return SPR_NECK2;
		case 20: return SPR_NECK3;
		case 21: return SPR_MIDDLE1;
		case 22: return SPR_MIDDLE2;
		case 23: return SPR_MIDDLE3;
		case 24: return SPR_KNEE1;
		case 25: return SPR_KNEE3;
		case 26: return SPR_WEB_OD1;
		case 27: return SPR_WEB_OD2;
		case 28: return SPR_WEB_OD3;
		case 29: return SPR_WEB_OD4;
		case 30: return SPR_KICK1;
		case 31: return SPR_KICK2;
		case 32: return SPR_HEADBUTT1;
		case 33: return SPR_HEADBUTT2;
		case 34: return SPR_FRONT1;
		case 35: return SPR_FRONT2;
		case 36: return SPR_FRONT3;
		case 37: return SPR_SPIN1;
		case 38: return SPR_SPIN2;
		case 39: return SPR_SPIN3;
		case 40: return SPR_VICTORY1;
		case 41: return SPR_VICTORY2;
		case 42: return SPR_VICTORY3;
		case 43: return SPR_TOUCHE2;
		case 44: return SPR_TOUCHE1;
		case 45: return SPR_FALL1;
		case 46: return SPR_FALL2;
		case 47: return SPR_FALL3;
		case 48: return SPR_DEATH1;
		case 49: return SPR_DEATH2;
		case 50: return SPR_DEATH3;
		case 51: return SPR_DECAP1;
		case 52: return SPR_DECAP2;
		case 53: return SPR_DECAP3;
		case 54: return SPR_DECAP4;
		case 55: return SPR_DRAX1;
		case 56: return SPR_DRAX2;
		case 57: return SPR_MARIANNA1;
		default: return SPR_STAND;
	}
}
#endif

void BarbarianRenderFrame(const BarbarianState *g){
	BarbarianSpiFrameBudgetReset();

#if BARB_DEBUG_WALK_SPRITE
	BarbarianCurrentSpanClear();
	BarbarianProcessDebugWalkSprites(g, 0U);
	BarbarianRestoreActiveDirty();
	ResetSprites();
	BarbarianProcessDebugWalkSprites(g, 1U);
#else
	BarbarianRestoreActiveDirty();
	ResetSprites();
	s16 ax;
	s16 bx;
	u8 aflags = 0U;
	u8 bflags = BARB_SPRITE_PLAYER_B;
	u8 poseA = g->spriteA;
	u8 poseB = g->spriteB;
	/* touche4/Fall4 only update the original HUD; the fighter image holds. */
	if(poseA == 58U || poseA == 59U) poseA = barbHeldPoseA;
	else barbHeldPoseA = poseA;
	if(poseB == 58U || poseB == 59U) poseB = barbHeldPoseB;
	else barbHeldPoseB = poseB;

	if(g->sens == 6){
		ax = ((s16)g->xA - 1) * 4;
		bx = ((s16)g->xB - 5) * 4;
	}else{
		ax = ((s16)g->xA - 5) * 4;
		bx = ((s16)g->xB - 1) * 4;
		aflags |= BARB_SPRITE_FLIP_X;
		bflags |= BARB_SPRITE_FLIP_X;
	}
	if(poseA == 14U || poseA == 16U) aflags ^= BARB_SPRITE_FLIP_X;
	if(poseB == 14U || poseB == 16U) bflags ^= BARB_SPRITE_FLIP_X;

	if(g->xA < 39)
		BlitSprite(ax, ((s16)g->yFA - 2) * 4, BarbarianMapOriginalSprite(poseA), aflags);
	if(g->xB < 39)
		BlitSprite(bx, ((s16)g->yFB - 2) * 4, BarbarianMapOriginalSprite(poseB), bflags);
#endif
}

#if BARB_NET
#include "network/barbarian_net.inc"
#endif

int main(void){
#if BARB_M748_FULL_DEMO_TEST
	BarbarianVideoDemoOnlyInit();
	while(1)
		;
#else
	BarbarianInput input;
#if !BARB_DEBUG_SKIP_GAMEPLAY
	BarbarianClock clock = {1U, 0U, 0U};
#endif

	BarbarianVideoInit();
#if BARB_NET
	SetUserPostVsyncCallback(BarbarianNetworkCapture);
#endif
#if !BARB_DEBUG_SKIP_GAMEPLAY
	BarbarianInit(&barb);
#endif

	while(1){
		WaitVsync(1);
#if BARB_NET
		barbNetwork.clock+=GetVsyncCounter()*17U;
#endif
		ClearVsyncCounter();
		BarbarianDebugStatsReset();
		BarbarianAudioVsync();

#if BARB_RENDER_FIRST
		/* Use the largest safe SPI window immediately after VSync.
		 * Input/gameplay for the next visual frame runs after rendering,
		 * while Mode 748 is scanning or during later blank time. */
#if BARB_DEBUG_WALK_SPRITE
		barbDebugRenderPhase++;
		if(barbDebugRenderPhase >= BARB_DEBUG_RENDER_INTERVAL){
			barbDebugRenderPhase = 0U;
			BarbarianRenderFrame(&barb);
			barbLastFrameVsyncs = (u8)(GetVsyncCounter() + 1U);
			BarbarianDebugDrawVsyncCounter(barbLastFrameVsyncs);
			barbDebugAnimFrame++;
		}
#else
		BarbarianRenderFrame(&barb);
		barbLastFrameVsyncs = (u8)(GetVsyncCounter() + 1U);
		BarbarianDebugDrawVsyncCounter(barbLastFrameVsyncs);
#endif

		BarbarianReadInput(&input);
		BarbarianDebugBgCycle(&input);
#if !BARB_DEBUG_SKIP_GAMEPLAY
		if(
#if BARB_NET
		   !BarbarianNetworkFrame(&input,&clock) &&
#endif
		   BarbarianClockPoll(&clock, &input.p1, &input.p2))
			BarbarianTick(&barb, &input);
#endif
#else
		BarbarianReadInput(&input);
		BarbarianDebugBgCycle(&input);
#if !BARB_DEBUG_SKIP_GAMEPLAY
		if(
#if BARB_NET
		   !BarbarianNetworkFrame(&input,&clock) &&
#endif
		   BarbarianClockPoll(&clock, &input.p1, &input.p2))
			BarbarianTick(&barb, &input);
#endif
#if BARB_DEBUG_WALK_SPRITE
		barbDebugRenderPhase++;
		if(barbDebugRenderPhase >= BARB_DEBUG_RENDER_INTERVAL){
			barbDebugRenderPhase = 0U;
			BarbarianRenderFrame(&barb);
			barbLastFrameVsyncs = (u8)(GetVsyncCounter() + 1U);
			BarbarianDebugDrawVsyncCounter(barbLastFrameVsyncs);
			barbDebugAnimFrame++;
		}
#else
		BarbarianRenderFrame(&barb);
		barbLastFrameVsyncs = (u8)(GetVsyncCounter() + 1U);
		BarbarianDebugDrawVsyncCounter(barbLastFrameVsyncs);
#endif
#endif
	}
#endif
	return 0;
}
