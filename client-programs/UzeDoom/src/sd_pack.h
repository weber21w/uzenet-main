/*
 * sd_pack.h - Compact SDv1/SDv2/SDHC + FAT16/FAT32 reader for UZEDOOM.DAT.
 *
 * Looks for UZEDOOM.DAT on the SD root directory first, then falls back to
 * reading a bundled UZFILES1 UZEDOOM.DAT inside UZEDOOM.UZE (offset 61952).
 * Streams maps directly into 128 KiB SPI RAM at SPIRAM_MAP_BASE (0x04000).
 */
#ifndef UZEDOOM_SD_PACK_H
#define UZEDOOM_SD_PACK_H

#include <stdint.h>
#include "doom_map_types.h"

/* Initialize SD card, mount FAT16/FAT32, locate UZEDOOM.DAT, cache directory in SPI RAM.
 * Returns number of maps found (0 on failure). */
uint8_t sd_pack_init(void);

/* Return cached map count (0..UZ_MAX_MAPS). */
uint8_t sd_pack_map_count(void);

/* Read a directory entry (from SPI RAM cache). Returns 1 on success. */
uint8_t sd_pack_get_entry(uint8_t idx, UzPackEntry *out);

/* Load map `idx` from SD card into SPI RAM at SPIRAM_MAP_BASE and populate `out_hdr`.
 * Returns 1 on success, 0 on I/O error. */
uint8_t sd_pack_load_map(uint8_t idx, UzMapHeader *out_hdr);

#endif /* UZEDOOM_SD_PACK_H */
