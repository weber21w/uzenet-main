#pragma once
#include "archive.h"
#include "actor_spawn.h"
#include "springs.h"

/* Kind-14 MMW1 data is loaded/CRC-checked from the UZE dependency into the
   fixed SPI region. Bind validates its header and stream terminator before
   enabling the readers. A failed bind disables both readers. */
void MmWorldDataInvalidate(void);
uint8_t MmWorldDataBind(const MmAssetRange *range,uint8_t course);
#ifdef MM_UNIFIED_BACKGROUND
/* Bound source identity; loading invalidates pending renderer contexts. */
uint8_t MmWorldDataCourse(void);
#endif
/* Foreground SPI reads; a rejected argument must perform no I/O. */
uint8_t MmWorldDataRead(uint32_t address,uint8_t *out,uint16_t bytes);
#ifdef MM_WORLD_BANNER_ART
/* MMW2 preserves the spawn/spring prefix and appends the exact course atlas.
   Readonly, bounded SPI access; no SD reads. Invalid/unbound requests do no I/O. */
uint8_t MmBannerArtRead(uint16_t offset,uint8_t *out,uint8_t bytes);
#endif
