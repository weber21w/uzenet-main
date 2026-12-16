#pragma once
#include "overlay_stage.h"

#ifdef MM_BANNER_FLAT_ART
#if !defined(MM_WORLD_VERSIONED) || !defined(MM_MARKER_CACHE)
#error Flat coverage requires versioned history and the relocated marker cache
#endif
#ifdef MM_WORLD_BLACK
#define MM_BANNER_COVERAGE_BASE 0xd360UL
#else
#define MM_BANNER_COVERAGE_BASE 0xd2b0UL
#endif
typedef char MmCoverageAfterActors[MM_ACTOR_BANK_BASE+MM_WORLD_BANK_STRIDE*MM_WORLD_VERSION_BANKS<=MM_BANNER_COVERAGE_BASE?1:-1];
typedef char MmCoverageBeforeHistory[MM_BANNER_COVERAGE_BASE+1024UL<=MM_WORLD_HISTORY_BASE?1:-1];
typedef char MmCoverageMarkersRelocated[MM_MARKER_DATA_BASE>=65536UL?1:-1];
#else
#define MM_BANNER_COVERAGE_BASE 0xc500UL
#endif
#define MM_BANNER_COVERAGE_BYTES 1024u
/* Only complete native cell bounds qualify for the table. Return zero for
   checked-raster fallback, one after OR-ing exact coverage, two on read failure. */
/* Nonzero glyph identity when eligible; no I/O or mutation. */
uint8_t MmBannerCoverageEligible(const OverlayActor *actor,uint8_t camera_x);
uint8_t MmBannerCoverageMasks(const OverlayActor *actor,uint8_t camera_x,
                             uint8_t camera_y,uint8_t *masks);
