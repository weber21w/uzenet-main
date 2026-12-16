#pragma once
#include <stdint.h>
#include "spi_layout.h"
#include "overlay.h"

/* One contiguous physical-row run. Both the ordinary and staged compositor
   use the same clipped rolling-art rasterizer, with distinct caller scratch.
   A single <=8-row source span may cross the middle of the16-row actor.
   column+tiles is at most28, the checked viewport width. */
typedef struct {uint8_t x,y,row,column,tiles;} MmOverlaySpan;
void MmOverlayRollingRow(const OverlayActor *actor,const MmOverlaySpan *span,
                         uint8_t *destination,uint8_t *scratch);
#ifdef MM_UNIFIED_OVERLAY
/* Merge checked native railing cache tiles in painter order. Bind has proved
   the fixed world coordinates and all four phase groups. No state is retained. */
uint8_t MmOverlayRailRow(const OverlayActor *actor,const MmOverlaySpan *span,uint8_t *destination);
/*256-clock units for the count walk plus row merge; no SPI or mutation. */
uint8_t MmOverlayRailUnits(uint8_t glyph,uint8_t x,uint8_t row,uint8_t column,uint8_t tiles);
#endif

/* Foreground-only planner mode:0 publishes normally,1 measures read-only,
   2 builds checked Practice records/rows in the private LUT workspace and
   retains tile intervals in the borrowed clips instead of pixel bounds.
   A staged caller must restore0 after the planner, including errors. */
extern uint8_t mm_overlay_measure_mode;
uint8_t OverlayBuildRecordsAt(const uint32_t *,uint8_t *,uint8_t *);
/* Copy1..6 complete32-byte tiles between disjoint foreground buffers. */
void MmOverlayCopyTiles(uint8_t *destination,const uint8_t *source,uint8_t tiles);

/* Practice only: cold binding owns checked geometry and the unused LUT half.
   Begin keeps the projected actor list and background/camera immutable until
   publication or reset. Other foreground work may borrow masks and clips.
   A Step renders at most tile_limit contiguous tiles in one physical row,
   capped at four, or copies that many prepared tiles into unreferenced RAM.
   The opaque-background profile permits six rendered tiles when its live
   lease is at most18: slots36..41 become temporary192-byte row scratch.
   They lie beyond all new tiles and RAM shadows. Cold/menu leases and all
   other profiles keep the four-tile caller-buffer limit.
   Old row/record/count metadata and the active tile prefix remain immutable.
   Prefix batches use spare RAM beyond both image counts when a whole batch
   fits; otherwise they use the checked SPI staging interval. Each dynamic
   tag records its source, so one preparation may use both RAM and SPI.
   A completely retained image can be ready immediately after Begin.
   A zero quota leaves either preparation phase unchanged.
   These entry points never publish the camera or clear the frontend busy flag. */
uint8_t MmOverlayStageBegin(uint8_t camera_x,uint16_t camera_y,uint8_t *workspace);
uint8_t MmOverlayStageStep(uint8_t *workspace,uint8_t tile_limit);
#ifdef MM_DEFERRED_PRACTICE_ROW_BUDGET
/* Meter live RAM-shadow rows; cold/menu calls keep Quota's
   existing bounds. Zero/insufficient units make no pixel/cursor progress. */
uint8_t MmOverlayStageBudget(uint8_t *workspace,uint8_t units);
/* Readonly source-row reservation: low byte units, high byte contacts.
   The caller has checked0..8 actors and keeps their projected list pinned. */
uint16_t MmOverlayRowCost(uint8_t physical,uint8_t right,uint8_t width,uint8_t actors) __attribute__((pure));
#endif
/* Prepare immutable cached tiles only in unreferenced tail slots. Protected
   cached prefix tiles are read once, during final publication. */
uint8_t MmOverlayStageCopy(uint8_t *workspace,uint8_t tile_limit);
uint8_t MmOverlayStageReady(void);
/* Cached copies may yield to history preparation while rendering remains. */
uint8_t MmOverlayStageRendering(void);
uint8_t MmOverlayStageCount(void);
/* Available and returned costs use256-clock units. Quota bit7 selects Copy;
   the remaining bits give its tile limit. These are component
   reservations; the caller separately retains audio/publication headroom. */
uint8_t MmOverlayStageQuota(uint8_t clocks);
/* Clock counts avoid256-clock rounding of the publication reservation. */
uint16_t MmOverlayStagePublishClocks(void);
void MmOverlayStageReset(void);
/* Caller must reserve a complete transfer/publication window. On any error,
   keep video unpublished: a failed drain can have replaced some old pixels.
   Records/count are committed only after every staged tile has been read. */
uint8_t MmOverlayStagePublish(void);

/* Platform adapters check offset+bytes against MM_OVERLAY_STAGE_BYTES.
   Writes must be verified before returning success. The interval is immutable
   between a successful Step and publication; no SD operation is permitted. */
uint8_t MmOverlayStageWrite(uint16_t offset,const uint8_t *data,uint8_t bytes);
uint8_t MmOverlayStageRead(uint16_t offset,uint8_t *data,uint8_t bytes);
