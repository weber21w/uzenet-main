#pragma once
#include "archive.h"
extern MmArchive mm_archive;
/* All calls require ready clear and exclusive foreground SPI ownership.
   Finds a matching embedded archive in an 8.3-visible UZE in the SD root.
   Directory order is irrelevant when multiple copies carry the same archive. */
/* Open requires 576 unpublished bytes: 64-byte parser scratch followed by a
   512-byte read cache, retained through subsequent loads. They may alias the
   unused foreground tile pool. The MM_QUAD_OVERLAY profile also places its
   42-byte FATFS immediately after that cache (618 total unpublished bytes). */
uint8_t MmStorageOpen(uint8_t *scratch);
uint8_t MmStorageLoad(uint8_t course,uint8_t *scratch);

/* End SD workspace ownership before reusing it for reconstruction/rendering.
   A new Open is required before further archive reads. */
void MmStorageRelease(void);
