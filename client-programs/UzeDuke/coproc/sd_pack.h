/*
 * sd_pack.h - Compact SDv1/SDv2/SDHC + FAT16/FAT32 reader for UZEDUKE.DAT.
 *
 * Looks for UZEDUKE.DAT on the SD root directory first, then falls back to
 * reading a bundled UZFILES1 UZEDUKE.DAT inside UZEDUKE.UZE (offset 61952).
 * Streams maps into 128 KiB SPI RAM at SPIRAM_MAP_BASE (0x04000) and music
 * tracks into SPIRAM_MUSIC_BASE (0x10000).
 */
#ifndef UZEDUKE_SD_PACK_H
#define UZEDUKE_SD_PACK_H

#include <stdint.h>
#include "duke_map_types.h"

uint8_t sd_pack_init(void);
uint8_t sd_pack_map_count(void);
uint8_t sd_pack_get_entry(uint8_t idx, DukePackEntry *out);
uint8_t sd_pack_load_map(uint8_t idx, DukeMapHeader *out_hdr);
uint8_t sd_pack_music_count(void);
uint8_t sd_pack_load_music(uint8_t track_idx, uint32_t *out_bytes, uint8_t *out_div);

#endif /* UZEDUKE_SD_PACK_H */
