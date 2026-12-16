#pragma once
#include "archive.h"
#ifdef MM_QUAD_PACKED
#define MM_QUAD_SOURCE_RECORD_BYTES 7
#else
#define MM_QUAD_SOURCE_RECORD_BYTES 5
#endif
#ifdef MM_QUAD_OVERLAY
#define MM_QUAD_RECORD_BYTES 7
#define MM_QUAD_STAGE_SPAN 768
#define MM_QUAD_STAGE_BATCH 9
#ifdef MM_QUAD_GAME
#define MM_QUAD_ROW_BUDGET 2
#else
#define MM_QUAD_ROW_BUDGET 1
#endif
#else
#define MM_QUAD_RECORD_BYTES 5
#define MM_QUAD_STAGE_SPAN 512
#define MM_QUAD_STAGE_BATCH 12
#define MM_QUAD_ROW_BUDGET 2
#endif
#define MM_QUAD_WORKSPACE 161 /* row+guard (65), stream cache (64), slot bits (32) */
#define MM_QUAD_LIVE_WORKSPACE 129 /* Game mode uses the cold membership proof. */
enum { MM_QUAD_STREAM,MM_QUAD_ROWS,MM_QUAD_TABLE,MM_QUAD_BANDS,MM_QUAD_BAND_ROWS,MM_QUAD_SOURCES };
enum { MM_QUAD_OK,MM_QUAD_IO,MM_QUAD_FORMAT,MM_QUAD_CAMERA,MM_QUAD_SOURCE,MM_QUAD_JUMP };
#ifdef MM_QUAD_DELTA
#define MM_QUAD_INDEX_MASK 0x3fff
typedef struct {uint16_t band,at;uint8_t count,pos,selected;
#ifdef MM_CAMPAIGN_LOCAL
    uint8_t applied;
#endif
} MmQuadStage;
#else
#define MM_QUAD_INDEX_MASK 0xffff
typedef struct {uint16_t band,at,count,pos;} MmQuadStage;
#endif
typedef struct {
    MmAssetRange source[MM_QUAD_SOURCES];
    uint16_t height,anchor,prepared_band,view_top;
    MmQuadStage stage[2];
#ifdef MM_QUAD_OVERLAY
    /* Only one band can be partially prefetched. Delta mode borrows this
       cold-validation bitmap for a persistent eight-index block cache. */
    uint8_t stage_seen[32];
#endif
    int8_t direction;
    uint8_t valid,built;
#ifdef MM_CAMPAIGN_LOCAL
    uint8_t rows_written,stream_work; /* transferred records, bit 7 palette work */
#endif
} MmQuadBackground;
/* Caller owns unpublished SPI and LUT/workspace. Output: 65x256 panorama at
   SPI address zero, 1,024-byte RGB LUT, and the physical anchor of the ring.
   Publish only on success. Every rebind/build invalidates previous publication;
   partial writes after failure are never a usable background. */
uint8_t MmQuadBind(MmQuadBackground *background,const MmArchive *archive,
                   uint8_t course,uint8_t *scratch);
uint8_t MmQuadBuild(MmQuadBackground *background,uint16_t top,uint8_t *lut,uint8_t *workspace);
uint8_t MmQuadRead(uint32_t address,uint8_t *data,uint16_t bytes);
uint8_t MmQuadStageWrite(uint32_t address,const uint8_t *data,uint16_t bytes);
uint8_t MmQuadWrite(uint32_t address,const uint8_t *data,uint16_t bytes);

/* Move a published ring by at most two incoming rows (up to six for local campaign
   catch-up with the full stream quota). The caller owns SPI
   with busy set until success, then publishes the new camera atomically.
   The 264-line slot assignment protects the retained ring during band updates.
   Normal mode uses two 512-byte SPI band caches and stages at most 12 records.
   Overlay mode uses two 768-byte caches, nine records per call, and a separate
   32-byte active-slot bitmap, all within reserved SPI scratch at 0x1e000.
   Game mode permits two rows only without prefetch/palette work; a band
   change after the first row waits until the next field.
   Packed campaign mode gives palette batches over 16 records their own field;
   the retained ring remains valid and the incoming row follows next field.
   Fast motion can be capped to available rows; view_top is the actual camera.
   Normal work bytes persist since Build; overlay workspace may be overwritten;
   parse/bounds/I/O failures invalidate built. MM_QUAD_GAME requires complete
   cold validation and immutable sources before its live membership fast path.
   MM_QUAD_JUMP makes no changes and requests a deliberate full rebuild. */
uint8_t MmQuadMove(MmQuadBackground *background,uint16_t top,uint8_t *lut,uint8_t *workspace);

#ifdef MM_QUAD_OVERLAY
/* Convert during prefetch; commit alongside RGB while unpublished/busy. */
uint8_t MmQuadPackRecord(const uint8_t *rgb,uint8_t *packed);
uint8_t MmQuadPackedSlot(uint8_t slot,const uint8_t *packed);
uint8_t *MmQuadPackedCache(void);
#endif

#ifdef MM_QUAD_GAME
/* Gameplay reserves more compositor time while the enemy is also visible. */
extern uint8_t mm_quad_stage_budget;
#ifdef MM_CAMPAIGN_LOCAL
extern uint8_t mm_quad_no_paint,mm_quad_row_limit;
#endif
#define MM_QUAD_DEFER_PALETTE 128
/* Validate every immutable course row and admitted RGB quad before enabling
   gameplay's row-membership fast path. Requires an unpublished load barrier. */
uint8_t MmQuadValidate(MmQuadBackground *background,uint8_t *lut,uint8_t *work);
#endif
#ifdef MM_QUAD_PACKED
uint8_t MmQuadPackedRecordValid(const uint8_t *rgb_packed);
uint8_t MmQuadRefreshPacked(MmQuadBackground *background,const uint8_t *lut,uint8_t *packed,uint8_t *work);
#endif
