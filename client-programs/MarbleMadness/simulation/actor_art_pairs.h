#pragma once
#include "banner_art.h"
#define MM_ACTOR_PAIR_PAGE_BYTES 1280u
#define MM_ACTOR_PAIR_PAGE_BASE 0xc4c0u
#define MM_ACTOR_PAIR_TAIL_BASE 0x1d000UL
#define MM_ACTOR_PAIR_AERIAL_BASE 0x18000UL
#define MM_ACTOR_PAIR_SHARED_BASE 0x1f600UL
#define MM_ACTOR_PAIR_SHARED_BYTES 2560u
#define MM_ACTOR_PAIR_SPLIT (MM_ACTOR_PAIR_PAGE_BYTES+4096u)
#define MM_ACTOR_PAIR_BYTES MM_ACTOR_PAIR_SPLIT
#define MM_ACTOR_PAIR_PRACTICE_BYTES (MM_ACTOR_PAIR_SPLIT+MM_ACTOR_PAIR_SHARED_BYTES)
#define MM_ACTOR_PAIR_AERIAL_BYTES (MM_ACTOR_PAIR_PAGE_BYTES+16384u)
typedef char MmPairPageEndsBeforeActors[MM_ACTOR_PAIR_PAGE_BASE+MM_ACTOR_PAIR_PAGE_BYTES==MM_ACTOR_BANK_BASE?1:-1];
enum {MM_ACTOR_ART_ERROR,MM_ACTOR_ART_READY,MM_ACTOR_ART_EMPTY};
/* Logical page0..1279 is bank zero; the remaining bytes are the checked
   course-owned bank-one tail. Practice continues in the shared block after
   physics. A slice crossing either physical boundary is rejected.
   Producers keep every descriptor, palette and bitmap read on one side. */
uint8_t MmActorArtRead(uint16_t at,uint8_t *out,uint8_t bytes);
uint8_t MmActorArtBind(uint8_t course);
uint8_t MmActorArtLoad(uint8_t frame,uint8_t x,uint8_t y,uint8_t flags,uint8_t camera_x,MmBannerArt *out);
/* After Bind and the archive CRC/readback, omit the repeated header read.
   Descriptors and all slices remain bounded; no state or SRAM is retained. */
uint8_t MmActorArtLoadWork(uint8_t frame,uint8_t x,uint8_t y,uint8_t flags,uint8_t camera_x,MmBannerArt *out);
/* Private44-byte record: palette is an encoded sixteen-pair LUT; reserved is
   left padding0/1. variants[0] is the sole image; [1].source is full-image
   coverage (zero for an X suffix); [2].source is bitmap end; [3].width is the
   coverage dictionary size. This is not the legacy flat banner record. */
uint8_t MmActorArtRaster(const MmBannerArt *art,uint8_t x,uint8_t y,uint8_t flags,
                       const MmOverlaySpan *span,uint8_t *out,uint8_t *scratch);
/* Game path: load and paint in one call so validated geometry is consumed
   directly, without revalidating the same disposable record. work owns80
   bytes and is distinct from span/out. No validation of source slices or
   selected descriptors is omitted. EMPTY leaves the destination unchanged. */
uint8_t MmActorArtDraw(uint8_t frame,uint8_t x,uint8_t y,uint8_t flags,
                     const MmOverlaySpan *span,uint8_t *out,uint8_t *work);
