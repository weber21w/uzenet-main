#ifndef MEGALEMMINGS_LEVELS_H
#define MEGALEMMINGS_LEVELS_H

#ifdef MEGALEMMINGS_HOST
#include <stdint.h>
typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16; typedef uint32_t u32;
#else
#include <uzebox.h>
#include <stdint.h>
typedef uint32_t u32;
#endif

#define MEGALEMMINGS_PACK_MAGIC0 'U'
#define MEGALEMMINGS_PACK_MAGIC1 'Z'
#define MEGALEMMINGS_PACK_MAGIC2 'L'
#define MEGALEMMINGS_PACK_MAGIC3 'P'
#define MEGALEMMINGS_PACK_VERSION 15u
#define MEGALEMMINGS_PACK_HEADER_SIZE 32u
#define MEGALEMMINGS_PACK_ENTRY_SIZE 258u
#define LEVEL_SOURCE_LINK 0xffffu

enum {
    LEVELS_ERROR_NONE=0,
    LEVELS_ERROR_DATA_FILE,
    LEVELS_ERROR_HEADER_READ,
    LEVELS_ERROR_MAGIC,
    LEVELS_ERROR_VERSION,
    LEVELS_ERROR_DIRECTORY
};

#define LEVEL_PREVIEW_W 48u
#define LEVEL_PREVIEW_H 16u
#define LEVEL_PREVIEW_STRIDE (LEVEL_PREVIEW_W/8u)
#define LEVEL_PREVIEW_BYTES (LEVEL_PREVIEW_STRIDE*LEVEL_PREVIEW_H)
/* Pass 70 compacts the selector cache instead of retaining each full 258-byte
 * UZLP directory entry. The selector needs only title/author/meta (0..111),
 * preview (144..239), and timer/solution flags (256..257). Pass 72 packs the
 * completion bitmap into the unused tail after these fixed-size entries. */
#define LEVEL_SELECTOR_META_BYTES 112u
#define LEVEL_SELECTOR_PREVIEW_CACHE_OFFSET LEVEL_SELECTOR_META_BYTES
#define LEVEL_SELECTOR_TIME_CACHE_OFFSET (LEVEL_SELECTOR_META_BYTES+LEVEL_PREVIEW_BYTES)
#define LEVEL_SELECTOR_CACHE_ENTRY_SIZE (LEVEL_SELECTOR_TIME_CACHE_OFFSET+2u)
#define LEVEL_PALETTE_BYTES 16u
#define LEVEL_PALETTE_OFFSET 240u
#define LEVEL_TIME_OFFSET 256u
#define LEVEL_SOLUTION_FLAG 0x8000u
#define LEVEL_TIME_MASK 0x7fffu
#define MEGALEMMINGS_REPLAY_EVENT_SIZE 4u

#define LEVEL_FLAG_UNSUPPORTED_SKILL 0x0001u
#define LEVEL_FLAG_HAZARD            0x0002u
#define LEVEL_FLAG_MULTI_HATCH       0x0004u
#define LEVEL_FLAG_MULTI_GOAL        0x0008u
#define LEVEL_FLAG_TORUS             0x0010u
#define LEVEL_FLAG_POP_ADAPTED       0x0020u
#define LEVEL_FLAG_MISSING_GADGET    0x0040u
#define LEVEL_FLAG_GROUPS            0x0080u
#define LEVEL_FLAG_TIMED             0x0100u
#define LEVEL_FLAG_SCALE_ADAPTED     0x0200u
#define LEVEL_FLAG_MISSING_ASSET     0x0400u
#define LEVEL_FLAG_UNSUPPORTED_HAZARD 0x0800u
#define LEVEL_FLAG_INCOMPLETE_MASK (LEVEL_FLAG_UNSUPPORTED_SKILL|LEVEL_FLAG_UNSUPPORTED_HAZARD|LEVEL_FLAG_MISSING_GADGET|LEVEL_FLAG_MISSING_ASSET)

enum {
    LEVEL_STREAM_VISUAL_4BPP=0,
    LEVEL_STREAM_SOLID_TILES,
    LEVEL_STREAM_STEEL_TILES,
    LEVEL_STREAM_TRIGGER_GADGET,
    LEVEL_STREAM_COUNT
};
#define LEVEL_STREAM_TABLE_BYTES ((u8)(LEVEL_STREAM_COUNT*8u))
/* Legacy aliases retained for older host helpers. */
#define LEVEL_STREAM_VISUAL_CHUNKS LEVEL_STREAM_VISUAL_4BPP
#define LEVEL_STREAM_HAZARD_TILES LEVEL_STREAM_TRIGGER_GADGET

#define LEVEL_MAX_HATCHES 4u
#define LEVEL_MAX_EXITS   4u
#define LEVEL_SKILL_COUNT 14u

enum { LEVEL_PLODER_IMPLODER=0, LEVEL_PLODER_FLING=1 };
#define LEVEL_META_TORUS_X 0x01u
#define LEVEL_META_TORUS_Y 0x02u

typedef struct __attribute__((packed)) LevelHatch {
    u16 x;
    u8 yLo;
    s8 dir;
} LevelHatch;

typedef struct __attribute__((packed)) LevelExit {
    u16 x;
    u8 yLo;
} LevelExit;

typedef struct __attribute__((packed)) LevelMeta {
    u16 width;
    u16 height;
    u8 initial;
    u8 required;
    u8 releaseTicks;
    u8 skills[LEVEL_SKILL_COUNT];
    /* Two bytes retain the Pass 27 footprint while supporting all bundled
     * gadget counts: hatch 0..63, exit 0..31, ploder, torus X/Y. */
    u8 hatchMeta;
    u8 exitMeta;
    u16 sourceIndex;
    /* Two high Y bits for each of four hatches followed by four exits. */
    u16 gadgetYHigh;
    LevelHatch hatches[LEVEL_MAX_HATCHES];
    LevelExit exits[LEVEL_MAX_EXITS];
} LevelMeta;

static inline u16 Level_HatchY(const LevelMeta *m,u8 i){
    return (u16)m->hatches[i].yLo | (u16)(((m->gadgetYHigh>>(i*2u))&3u)<<8);
}
static inline u16 Level_ExitY(const LevelMeta *m,u8 i){
    return (u16)m->exits[i].yLo | (u16)(((m->gadgetYHigh>>(8u+i*2u))&3u)<<8);
}
static inline u8 Level_HatchCount(const LevelMeta *m){ return (u8)(m->hatchMeta&0x3fu); }
static inline u8 Level_ExitCount(const LevelMeta *m){ return (u8)(m->exitMeta&0x1fu); }
static inline u8 Level_PloderType(const LevelMeta *m){ return (u8)((m->hatchMeta>>6)&1u); }
static inline u8 Level_TorusX(const LevelMeta *m){ return (u8)(m->hatchMeta&0x80u); }
static inline u8 Level_TorusY(const LevelMeta *m){ return (u8)(m->exitMeta&0x20u); }

u8 Levels_Init(void);
u8 Levels_Ready(void);
u8 Levels_Error(void);
u16 Levels_Count(void);
u16 Levels_SingleCount(void);
u16 Levels_LinkIndex(void);
u8 Levels_GetMeta(u16 index,LevelMeta *out);
u8 Levels_GetText(u16 index,char *title,char *author);
u8 Levels_GetSourceIndex(u16 index,u16 *sourceIndex);
u8 Levels_BuildPreview(u16 index,const LevelMeta *meta,u8 *dst);
u8 Levels_GetPalette(u16 index,u8 *dst);
u8 Levels_GetTimeLimit(u16 index,u16 *seconds);
u8 Levels_HasSolution(u16 index);
u8 Levels_LoadSolution(u16 index);
u8 Levels_ReadSolutionEvent(u8 eventIndex,u8 *event4);
/* Pass 42/70: stage the compact solo-selector fields in otherwise disposable
 * SPI RAM. `scratchBytes` should be as large as the caller can safely lend
 * during the one-time loading screen; no persistent AVR SRAM is allocated. */
u8 Levels_CacheSelector(void *scratch,u8 scratchBytes);
u8 Levels_SelectorCacheReady(void);
/* Completion bits are packed into the unused tail immediately after the compact
 * selector directory. At the 609-level hard cap the directory+bits still fits
 * within the same 128,000-byte allocation. */
u8 Levels_CacheCompletionBits(const u8 *sourceBits,u16 *completed);
u8 Levels_CachedComplete(u16 index);
void Levels_InvalidateSelectorCache(void);

u8 Levels_BeginStream(u16 level,u8 stream,u32 *packedLength);
u8 Levels_BeginStreamOffset(u16 level,u8 stream,u32 relativeOffset,u32 *remaining);
/* Buffered world-load path: read all four descriptors once, then keep the data
 * cursor moving forward instead of revisiting the directory for every plane. */
u8 Levels_GetStreamTable(u16 level,u8 *table);
u8 Levels_BeginStreamTable(const u8 *table,u8 stream,u32 *packedLength);
u8 Levels_StreamRead(u8 *dst,u8 maxBytes,u8 *got);
u8 Levels_StreamByte(u8 *out);
u32 Levels_StreamRemaining(void);

#endif
