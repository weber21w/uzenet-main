#pragma once
#include "archive.h"

#define MM_TERRAIN_READY_BASE 0x1c000UL
#define MM_TERRAIN_READY_PHYSICS_BASE 0x1e800UL
#define MM_TERRAIN_READY_DYNAMIC_BASE 0x9800UL
#define MM_TERRAIN_READY_CELL_KIND 16u
#define MM_TERRAIN_READY_DYNAMIC_KIND 17u
#define MM_TERRAIN_READY_HEADER_BYTES 16u
#define MM_TERRAIN_READY_PHYSICS_HEADER_BYTES 12u

/* MTR1: magic4, course8, shapes8, world16, checkpoints8, initial[2],
   dynamic-present8, reserved[4]. Then shapes*80 row bytes and checkpoints*3.
   MPR1: magic4, course8, world-cells8, shapes8, dynamic-present8, reserved[4].
   Then diagonal grip bits, shapes*32 force nibbles, shapes*32 raw-void nibbles.
   Cells are descriptor16/checkpoint8 at5000 (7800 for Practice), rows*35*3.
   Dynamic IDs occupy9800, rows*35;255 means absent. All are archive payloads,
   never external runtime files. Bind validates every runtime record before use.
   ranges[0..3] are kinds5,13,16,17; their complete payloads are already checked
   and transferred by the unpublished archive loader. Borrows64 work bytes. */
uint8_t MmTerrainReadyPrepare(const MmAssetRange ranges[4],uint8_t course,uint8_t *work);
