#pragma once
#include <stdint.h>
#ifndef OVERLAY_TILE_LIMIT
#define OVERLAY_TILE_LIMIT 32
#endif

/* Private SPI compositor fixture. x is a viewport coordinate aligned to pairs;
   y may be pixel-aligned. Negative coordinates clip without wrapping actors. */
typedef struct { int16_t x,y; uint8_t kind,frame; } OverlayActor;
enum { OVERLAY_BLUE,OVERLAY_RED,OVERLAY_BLACK,OVERLAY_DIGIT,OVERLAY_MARKER,OVERLAY_CELL,OVERLAY_STRIP };
/* Native banner pose stores byte-sized OAM anchor X/Y directly; low kind
   bits retain the native palette flags. These actors bypass pair alignment. */
#define OVERLAY_BANNER 8u
enum { OVERLAY_OK,OVERLAY_CAMERA,OVERLAY_ACTORS,OVERLAY_ALIGNMENT,
       OVERLAY_ART,OVERLAY_CAPACITY,OVERLAY_PALETTE };
#ifdef MM_OVERLAY_DEFERRED
/* Read-only coverage masks for the deferred backend. It must capacity-check
   and pack all128 bytes before storing a pending plan. No count is returned. */
uint8_t OverlayMasksWithWork(uint8_t camera_x,uint8_t camera_y,uint8_t *workspace);
#endif
extern OverlayActor overlay_actors[8]; /* Aliases the disabled kernel sprite list. */
extern volatile uint8_t overlay_actor_count,overlay_tile_count;
extern uint8_t *overlay_quad_cache;
extern volatile uint8_t overlay_cache_reset;
/* Caller provides 512 persistent bytes (the pair-plane video LUT itself in
   MM_CAMPAIGN_LOCAL; a separate raw-pair cache in other profiles).
   Refresh before preparing after a LUT
   change. Failed conversions leave the cache invalid; a successful slot update
   preserves any pending full reset. Refresh only while unpublished/busy. */
void OverlayInit(uint8_t *cache);
uint8_t OverlayRefreshCache(void);
uint8_t OverlayRefreshSlot(uint8_t slot);
/* Caller owns SPI and unpublished tiles while quad_probe_busy is set. Publish
   camera/ready only after success; leave ready clear on any error. This bounded
   implementation is qualified separately from simulation and streaming. */
uint8_t OverlayPrepare(uint8_t camera_x,uint8_t camera_y);
#ifdef MM_COMPACT_ACTORS
/* Fixed 16px actors only. kind/frame have passed the planner's admission;
   out receives exactly128 existing alpha-encoded pair bytes. */
void OverlayDecodeActor(uint8_t kind,uint8_t frame,uint8_t *out);
#endif
#ifdef MM_QUAD_DELTA
/* Build coverage while tiles are unpublished. Stream work may overwrite its
   scratch masks; preparing again after movement clips to the committed view. */
uint8_t OverlayPlan(uint8_t camera_x,uint8_t camera_y);
#ifdef MM_CAMPAIGN_LOCAL
/* A separate128-byte mask buffer preserves the last published pixels until
   the caller decides whether this field has time to repaint them. The native
   marker profile additionally borrows six tail bytes (minimum134 total);
   its actual typed frame workspace provides136 bytes. */
uint8_t OverlayPlanWithWork(uint8_t camera_x,uint8_t camera_y,uint8_t *workspace);
#ifdef MM_CAMPAIGN_NET
/* Measure in separate scratch without changing published records or tiles.
   Success is 0x80|count; failures use the ordinary low-valued status codes.
   Commit immediately, with the same actors/camera, only if painting fits. */
uint8_t OverlayMeasureWithWork(uint8_t camera_x,uint8_t camera_y,uint8_t *workspace);
#ifdef MM_WORLD_SHARED_WORK
uint8_t OverlayCommitMeasured(uint8_t camera_x,uint8_t camera_y,uint8_t *workspace);
#else
uint8_t OverlayCommitMeasured(uint8_t *workspace);
#endif
#endif
#endif
/* Paint the last successful plan with unchanged actors and camera. Background
   streaming may run between planning and painting while publication is off. */
uint8_t OverlayPaint(uint8_t camera_x,uint8_t camera_y);
/* Actors have been projected to new_y. Retain the plan only when each clipped
   rectangle still occupies exactly the same physical tiles. */
uint8_t OverlayRelocate(uint8_t old_y,uint8_t new_y,uint8_t old_actors);
#endif
