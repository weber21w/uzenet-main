#pragma once
#include "actor_art_pairs.h"
#include "overlay_stage.h"

#define MM_CELL_PAGE_BYTES 1280u
#define MM_CELL_DESCRIPTORS 22u
#define MM_CELL_DESCRIPTOR_BASE 96u
/* Pointer table occupies96..139; keep reference offsets stable at272. */
#define MM_CELL_REFERENCE_BASE 272u
#define MM_CELL_TILE_BASE 768u
#define MM_CELL_VIEW_BASE 0xb780UL
#define OVERLAY_NATIVE_SPRING 12u

/* CNA4 derives count/Y/flags from actor identity and stores22 pointer words.
   Full rolling actors use two8x16 strips, preserving8px cells at prefixes
   and wrapped origins. Bytes640..767 hold player-only coverage footprints.
   Static/native-cell actors store prefix+1 in x's high byte (zero=full).
   Spring low x is unused. Partial rolling actors use frame bits2..3 for
   the first1..3 of their four native cells; zero retains all four. */
uint8_t MmActorCellsBind(uint8_t course);
uint8_t MmActorCellsStage(const uint8_t *phases);
uint8_t MmActorCellsDraw(const OverlayActor *,const MmOverlaySpan *,uint8_t *,uint8_t *);
uint8_t MmActorCellsLimit(OverlayActor *,uint8_t camera_x,uint8_t *remaining,uint8_t *scratch);
uint8_t MmActorCellsRowUnits(const OverlayActor *,const MmOverlaySpan *);

#include "springs.h"
#define MM_CELL_SORT_BASE (MM_CELL_VIEW_BASE+18u)
/* Must be called while the complete confirmed core still owns its storage. */
uint8_t MmActorCellsStageState(const MmSprings *state);

/* Fresh admitted banner/spring poses only; rolling/markers stay scene-owned. */
typedef struct {uint8_t phase[18],channel,count;} MmActorLimitCache;
typedef char MmActorLimitCacheAbi[sizeof(MmActorLimitCache)==20?1:-1];
/* Initialize channel=255 and preserve scratch for the whole private pass. */
uint8_t MmActorCellsLimitCached(OverlayActor *,uint8_t *,uint8_t *,MmActorLimitCache *);

/* Mask-only continuation:255 starts a fresh actor,0 completes,1..36 resumes
   at that descending cell cursor;254 signals failure. Pin pose/camera/phases
   until complete. Output is an OR union and may be partial on failure. */
uint8_t MmActorCellsMaskPart(const OverlayActor *,uint8_t,uint8_t,uint8_t,uint8_t *,uint8_t *);

/* Private admission predicate; caller validates actor/cursor and pins pose. */
uint8_t MmActorCellsFastMask(const OverlayActor *,uint8_t);

/* Private render paths require a successful course bind. Public functions
   continue reading descriptors directly and retain their malformed-data API. */
uint8_t MmActorCellsDrawPrepared(const OverlayActor *,const MmOverlaySpan *,uint8_t *,uint8_t *);
uint8_t MmActorCellsMaskPartPrepared(const OverlayActor *,uint8_t,uint8_t,uint8_t,uint8_t *,uint8_t *);
