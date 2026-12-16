#pragma once
#include <stdint.h>
#include "overlay_stage.h"
#define MM_BANNER_CACHE_BASE 0xc900UL
#define MM_BANNER_CACHE_BYTES 192u
#define MM_BANNER_CACHE_RECORD_BYTES 24u
#ifdef MM_BANNER_FLAT_ART
#define MM_BANNER_FLAT_BASE 0xc500UL
#define MM_BANNER_FLAT_BYTES 1216u
#define MM_BANNER_FLAT_DATA 368u
#define MM_BANNER_ART_SCRATCH_BYTES 36u
typedef char MmFlatBannerBeforeActors[MM_BANNER_FLAT_BASE+MM_BANNER_FLAT_BYTES==MM_ACTOR_BANK_BASE?1:-1];
#elif defined(MM_BANNER_BULK_CELLS)
#ifndef MM_BANNER_CACHED_ART
#error Bulk banner cells require the checked cached descriptor format
#endif
#define MM_BANNER_ART_SCRATCH_BYTES 40u
#else
#define MM_BANNER_ART_SCRATCH_BYTES 20u
#endif
typedef char MmBannerCacheBeforeActors[MM_BANNER_CACHE_BASE+MM_BANNER_CACHE_BYTES<=MM_ACTOR_BANK_BASE?1:-1];

/* BNA1 records retain the native cell offsets and palette symbols. The
   descriptor belongs to one bound course and must be discarded on loading.
   No storage here is persistent or part of a simulation/rollback snapshot. */
#ifdef MM_BANNER_FLAT_ART
typedef struct __attribute__((packed)) {
    int8_t x,y;
    uint8_t width,height;
    uint16_t source;
} MmBannerFlatVariant;
typedef struct __attribute__((packed)) {
    uint8_t palette[16],frame;
    int8_t native_y;
    uint8_t count,reserved;
    MmBannerFlatVariant variants[4];
} MmBannerArt;
typedef char MmBannerFlatVariantSize[sizeof(MmBannerFlatVariant)==6?1:-1];
typedef char MmBannerArtSize[sizeof(MmBannerArt)==44?1:-1];
uint8_t MmBannerFlatBind(uint8_t course);
#else
typedef struct __attribute__((packed)) {
    uint8_t frame,count;
    int8_t x,y;
    uint8_t width,height,first;
    int8_t native_y;
} MmBannerGlyph;
typedef struct __attribute__((packed)) {
    MmBannerGlyph glyph;
    uint8_t palette[16];
    uint8_t cells,tiles;
    uint8_t tile_count;
} MmBannerArt;
typedef char MmBannerArtSize[sizeof(MmBannerArt)==27?1:-1];
typedef char MmBannerGlyphSize[sizeof(MmBannerGlyph)==8?1:-1];
#endif

/* Validate and read a flag frame4..7, or Practice GOAL frame57..60. Invalid
   frame/null requests perform no I/O; other failures leave out unusable. */
uint8_t MmBannerArtLoad(uint8_t frame,MmBannerArt *out);
/* OR exact opaque-pixel tile coverage into128 existing physical-row mask
   bytes. This handles split native cells at X/Y zero and never sets columns
   outside the224px viewport. No mask/atlas state is retained between calls. */
uint8_t MmBannerArtMasks(const MmBannerArt *art,uint8_t x,uint8_t y,uint8_t flags,
                         uint8_t camera_x,uint8_t camera_y,uint8_t *masks,uint8_t *scratch);
/* Paint one checked physical tile-row span, preserving transparent pixels.
   x/y are the original byte-wrapped projection, BEFORE OAM's Y+1 and the
   viewport's Y-8. Native cells wrap their origins individually, never their
   individual pixels. flags are2/3 for flags,0..3 for GOAL lettering.
   destination holds tiles*32 alpha-encoded pair bytes. scratch holds
   MM_BANNER_ART_SCRATCH_BYTES bytes, including the transient cell list when
   bulk reads are enabled. No cell data survives this call.
   On an I/O/format failure the caller must discard its unpublished image;
   partial destination changes are allowed. This entry point never publishes. */
uint8_t MmBannerArtRow(const MmBannerArt *art,uint8_t x,uint8_t y,uint8_t flags,
                       const MmOverlaySpan *span,uint8_t *destination,uint8_t *scratch);

/* Shared ABI for game callers: tiles==0 ORs coverage, otherwise paints that
   span. This avoids retaining the convenience wrappers in the game ROM. */
uint8_t MmBannerArtRaster(const MmBannerArt *art,uint8_t x,uint8_t y,uint8_t flags,
                          const MmOverlaySpan *span,uint8_t *destination,uint8_t *scratch);
