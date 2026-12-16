#pragma once
#include "archive.h"
#ifdef MM_TERRAIN_READY
#include "terrain_ready.h"
#endif
enum {MM_TERRAIN_OK,MM_TERRAIN_SOURCE,MM_TERRAIN_FORMAT,MM_TERRAIN_IO};
extern volatile uint8_t mm_terrain_status;
/* Unpublished load barrier. Borrow 128 work bytes. Relocates MHT1 (or MHT2
   with MM_TERRAIN_TYPED; MHT4 with MM_SIM_CAMPAIGN) to
   1c000..1dfff, then expands cells at 5000..cfff, replacing archived CHR/map/art.
   Cells pack shape[15:10] and base+256[9:0]; supported shapes <=63 and bases
   -256..767. MHT4 instead expands 35-cell diagonal rows as descriptor16 +
   checkpoint8 at 5000..847f (maximum); shapes and the native checkpoint
   U/V/fallback table stay at 1c000..1dfff. Validate the complete trailer before
   publishing. Checkpoint reads require the matching loaded course and latch
   SPI/malformed-record faults just like surface reads.
   The first gameplay profile keeps art in flash. Reload before retry. */
uint8_t MmTerrainPrepare(const MmAssetRange *source,uint8_t *work);
#ifdef MM_SIM_CAMPAIGN
/* Bind MMP4 only after its matching MHT4 terrain is prepared. Validate native
   force nibbles and void-only base corrections before publishing. Uses <=128
   work bytes; immutable metadata stays at 1e800..1ffff. Expand the sparse native
   phase runs into 9800..a97f after MHT4 relocation, clear of raster staging. */
uint8_t MmTerrainPhysicsPrepare(const MmAssetRange *source,uint8_t *work);
#endif
uint8_t MmTerrainRead(uint32_t address,uint8_t *data,uint16_t bytes);
uint8_t MmTerrainWrite(uint32_t address,const uint8_t *data,uint16_t bytes);
/* SurfaceDepth in terrain.h is the fault-latching runtime entry point. */

/* Runtime cache misses and prepared-loader slices use previously validated cell/shape addresses in bank
   0 (5000..cfff), bank 1 (c000..dfff), or MMP4 metadata (1:e800..ffff).
   Avoid generic 32-bit range scans. */
uint8_t MmTerrainCachedRead(uint8_t bank,uint16_t address,uint8_t *data,uint8_t bytes);
