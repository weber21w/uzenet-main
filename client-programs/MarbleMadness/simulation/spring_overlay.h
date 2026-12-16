#pragma once
#include "actor_art_pairs.h"
#include "overlay_stage.h"

#define OVERLAY_SPRING 12u
#define MM_SPRING_VIEW_BASE 0xb780UL
#define MM_SPRING_VIEW_BYTES 18u
/* SPR1 occupies previously unused padding in Aerial's checked BPA1 tail.
   Header16, alpha tiles384, opacity rows96, fine-phase footprints384. */
#define MM_SPRING_ASSET_BYTES 880u
#define MM_SPRING_ASSET_OFFSET (MM_ACTOR_PAIR_AERIAL_BYTES-MM_SPRING_ASSET_BYTES)
typedef char MmSpringViewBeforeMusic[MM_SPRING_VIEW_BASE+MM_SPRING_VIEW_BYTES<=MM_AUDIO_MUSIC_BASE?1:-1];
typedef char MmSpringViewAfterMetadata[MM_SPRING_VIEW_BASE>=0xb580UL+88?1:-1];

uint8_t MmSpringOverlayBind(void);
/* Stage the checked confirmed snapshot before exposing its view. The caller
   must retain this private phase copy through all masks/paint/publication,
   and fail the load on a partial write. It changes no canonical bytes. */
uint8_t MmSpringOverlayStage(const uint8_t *phases);
/* Provisional component reservation, requiring linked timing qualification. */
uint8_t MmSpringOverlayRowUnits(const OverlayActor *,const MmOverlaySpan *);
/* actor.frame is channel0..2; actor.y is native projected Y. Native cells
   ignore actor.x/flags. span.tiles==0 requests exact coverage; otherwise
   draw into unpublished alpha tiles. scratch owns80 disjoint bytes.
   Failure can leave partial private output; never publish that output. */
uint8_t MmSpringOverlayDraw(const OverlayActor *actor,const MmOverlaySpan *span,
                             uint8_t *out,uint8_t *scratch);
