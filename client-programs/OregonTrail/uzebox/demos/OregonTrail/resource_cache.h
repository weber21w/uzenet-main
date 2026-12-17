#pragma once
#include <stdint.h>

/* Oregon packed dependency.  The first <=64 KiB is the resident runtime cache
 * preloaded into SPI-RAM bank 1.  Larger later-landmark PCK screens live in a
 * cold section of the same UZE and are loaded on demand. The final dependency
 * also contains the embedded journey/endgame ROMs and OTST footer. */

enum {
    OREGON_CACHE_OK = 0,
    OREGON_CACHE_ERR_FS = 1,
    OREGON_CACHE_ERR_NOT_FOUND = 2,
    OREGON_CACHE_ERR_READ = 3,
    OREGON_CACHE_ERR_HEADER = 4,
    OREGON_CACHE_ERR_CHECKSUM = 5,
    OREGON_CACHE_ERR_NEXT = 6,
    OREGON_CACHE_ERR_UZE_HEADER = 7,
    OREGON_CACHE_ERR_SEEK = 8
};

uint8_t OregonCacheInitFilesystem(void);
uint8_t OregonCacheLocatePackedDependency(void);
uint8_t OregonCacheLoadNextSector(void);
uint8_t OregonCacheReady(void);
uint8_t OregonCacheError(void);
/* Raw Bootlite FS_Init() result: 0 success, 1..7 from Bootloader5 FAT/SD
 * initialization, or BOOTLITE_ERR_BOOTLOADER_REQUIRED (0x80). */
uint8_t OregonCacheFilesystemDetail(void);
uint16_t OregonCacheSectorsLoaded(void);
void OregonCacheRead(uint16_t offset, void *dst, uint16_t len);

uint8_t OregonDependencyLoadToSpi(uint32_t dependency_offset, uint16_t len, uint8_t bank, uint16_t address);
/* Caller disables rendering; shared filesystem/buffer avoid another 512 bytes
 * of SRAM. Success programs the requested stage and does not return. */
uint8_t OregonCacheEnterStage(uint8_t stage);
