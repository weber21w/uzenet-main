#pragma once
#include <stdint.h>

/* The filename extension is also the first three bytes of this signature. */
#define MM_UZE_SIGNATURE "UZEBOX"
#ifdef __AVR__
typedef __uint24 MmSpiAddress;
#else
typedef uint32_t MmSpiAddress;
#endif

/* Campaign formats 21/22/23/24 include native motion terrain and MMW1 actor data.
   Format28 drops unused legacy CHR/maps/sprite copies, puts palettes at4ff0
   and derives height from the row-offset table. It reserves1ac00..1bfff for
   the Practice MRC1/v2 tile cache, below
   terrain relocation at1c000. Practice source graphics must end below it;
   other courses may reuse that source interval while the cache is inactive.
   The intermediate25..27 cache layouts are intentionally rejected.
   Format24 additionally requires kind15 Practice art at d2b0..d6b7, between
   the immutable world images and history. Only the marker profile admits it.
   Kind14 uses ac00..adff, disjoint from sound, actors and history. MMP4 uses
   high 1e800..1ffff; large music lives at b800..c460, sprites at c500..c9bf; auxiliary sound at a980..abc4.
   Fixed target bounds also reject the earlier MMP2 layout. Suffixes are hex.
   Reject older campaign families during SD discovery, before selecting them.
   Legacy fixed-course archives keep their existing format identities. */
#ifdef MM_MARKER_BACKGROUND
#if !defined(MM_MARKER_CACHE) || !defined(MM_MARKER_STAGE)
#error Background rail archive requires the cached staged profile
#endif
#ifdef MM_BACKGROUND_TILES
#ifdef MM_WORLD_BANNER_ART
#ifdef MM_BANNER_PLANAR_ART
#ifndef MM_BOUNDED_QUAD_ROWS
#error Planar banner archive requires bounded original rows
#endif
#ifdef MM_BANNER_FLAT_ART
#ifdef MM_BANNER_COVERAGE
#ifndef MM_WORLD_VERSIONED
#error Flat coverage requires versioned history above the actor image banks
#endif
#ifdef MM_WORLD_BLACK
#ifdef MM_TERRAIN_READY
#ifdef MM_ACTOR_PAIR_ART
#define MM_ARCHIVE_MAGIC "MMBU"
#define MM_ARCHIVE_VERSION 46
#elif defined(MM_HAZARD40_ART)
#define MM_ARCHIVE_MAGIC "MMBP"
#define MM_ARCHIVE_VERSION 41
#else
#define MM_ARCHIVE_MAGIC "MMBO"
#define MM_ARCHIVE_VERSION 40
#endif
#else
#define MM_ARCHIVE_MAGIC "MMBN"
#define MM_ARCHIVE_VERSION 39
#endif
#else
#define MM_ARCHIVE_MAGIC "MMBM"
#define MM_ARCHIVE_VERSION 38
#endif
#else
#define MM_ARCHIVE_MAGIC "MMBL"
#define MM_ARCHIVE_VERSION 37
#endif
#elif defined(MM_BANNER_COVERAGE)
#ifdef MM_BANNER_CACHED_ART
#define MM_ARCHIVE_MAGIC "MMBK"
#define MM_ARCHIVE_VERSION 36
#else
#define MM_ARCHIVE_MAGIC "MMBI"
#define MM_ARCHIVE_VERSION 34
#endif
#else
#define MM_ARCHIVE_MAGIC "MMBH"
#define MM_ARCHIVE_VERSION 33
#endif
#elif defined(MM_BOUNDED_QUAD_ROWS)
#define MM_ARCHIVE_MAGIC "MMBG"
#define MM_ARCHIVE_VERSION 32
#else
#define MM_ARCHIVE_MAGIC "MMBF"
#define MM_ARCHIVE_VERSION 31
#endif
#else
#define MM_ARCHIVE_MAGIC "MMBE"
#define MM_ARCHIVE_VERSION 30
#endif
#else
#define MM_ARCHIVE_MAGIC "MMBD"
#define MM_ARCHIVE_VERSION 29
#endif
#elif defined(MM_MARKER_CACHE)
#define MM_ARCHIVE_MAGIC "MMBC"
#define MM_ARCHIVE_VERSION 28
#elif defined(MM_MARKER_RENDER)
#define MM_ARCHIVE_MAGIC "MMB8"
#define MM_ARCHIVE_VERSION 24
#elif defined(MM_QUAD_DELTA)
#define MM_ARCHIVE_MAGIC "MMB7"
#define MM_ARCHIVE_VERSION 23
#elif defined(MM_QUAD_PACKED)
#ifdef MM_CAMPAIGN
#define MM_ARCHIVE_MAGIC "MMB6"
#define MM_ARCHIVE_VERSION 22
#else
#define MM_ARCHIVE_MAGIC "MMA4"
#define MM_ARCHIVE_VERSION 4
#endif
#elif defined(MM_CAMPAIGN)
#define MM_ARCHIVE_MAGIC "MMB5"
#define MM_ARCHIVE_VERSION 21
#else
#define MM_ARCHIVE_MAGIC "MMA2"
#define MM_ARCHIVE_VERSION 2
#endif

#define MM_ARCHIVE_BASE 61952UL
#define MM_ARCHIVE_CAPACITY 131072UL
#define MM_ARCHIVE_SCRATCH 64
#define MM_ARCHIVE_NO_COURSE 255

enum {
    MM_ARCHIVE_OK, MM_ARCHIVE_IO, MM_ARCHIVE_UZE, MM_ARCHIVE_HEADER,
    MM_ARCHIVE_SOURCE, MM_ARCHIVE_CATALOG, MM_ARCHIVE_BOUNDS,
    MM_ARCHIVE_CRC, MM_ARCHIVE_COURSE, MM_ARCHIVE_RAM, MM_ARCHIVE_SD,
    MM_ARCHIVE_NOT_FOUND, MM_ARCHIVE_BOOTLOADER
};
typedef struct {
    uint32_t bytes, catalog_crc;
    uint16_t count;
    uint8_t valid, loaded_course;
} MmArchive;

/* Transport must complete/deselect SD before returning a read, and complete/
   deselect SPI RAM before returning a write. These functions run only during
   unpublished loading; they are never safe to call against a live SPI raster. */
uint8_t MmArchiveRead(uint32_t file_offset, uint8_t *data, uint16_t bytes);
uint8_t MmArchiveWrite(uint32_t ram_address, const uint8_t *data, uint16_t bytes);

/* One caller-owned 64-byte scratch buffer; no heap or sector-sized local.
   Catalogs v2/v3/v4 use monotonically ordered, disjoint payloads, and ascending
   targets within each shared destination region. Loading validates selected
   payloads before writing, checks them again while writing, and publishes
   loaded_course only after every transfer and final catalog check succeeds. */
uint8_t MmArchiveOpen(MmArchive *archive, uint32_t file_bytes, uint8_t *scratch);
uint8_t MmArchiveLoad(MmArchive *archive, uint8_t course, uint8_t *scratch);
#ifdef MM_MARKER_BACKGROUND
/* Shared cold checksum worker. Archive chunks and the typed rail extension
   are at most64 bytes; this entry admits at most255 bytes per call. */
uint32_t MmArchiveCrc32Update(uint32_t crc,const uint8_t *data,uint8_t bytes);
#endif

/* Every validated destination interval is below 64 KiB. Campaign descriptors
   retain the full SPI address and the checked 16-bit payload length. */
typedef struct {
    MmSpiAddress target;
#if defined(MM_CAMPAIGN) || defined(MM_SIM_CAMPAIGN)
    uint16_t bytes;
#else
    uint32_t bytes;
#endif
} MmAssetRange;
uint8_t MmArchiveFind(const MmArchive *archive,uint8_t course,uint16_t kind,
                      MmAssetRange *range,uint8_t *scratch);
