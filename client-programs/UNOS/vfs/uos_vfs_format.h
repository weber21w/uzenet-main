#pragma once
#include <stdint.h>

/* UOSFS v1 is deliberately simple and sector/block aligned. The filesystem
 * image itself is always exactly 64 MiB and begins immediately after the
 * 121-sector (512-byte header + 60 KiB program) UZE record. */
#define UOS_VFS_MAGIC             "UOSFS1\0"
#define UOS_VFS_MAGIC_BYTES       8u
#define UOS_VFS_VERSION           1u
#define UOS_VFS_IMAGE_BYTES       67108864UL
#define UOS_VFS_SECTOR_BYTES      512u
#define UOS_VFS_BLOCK_BYTES       4096u
#define UOS_VFS_SECTORS_PER_BLOCK 8u
#define UOS_VFS_TOTAL_BLOCKS      16384u
#define UOS_VFS_BITMAP_BLOCK      1u
#define UOS_VFS_ROOT_BLOCK        2u
#define UOS_VFS_ROOT_BLOCKS       2u
#define UOS_VFS_DATA_BLOCK        4u
#define UOS_VFS_ROOT_ENTRIES      128u
#define UOS_VFS_DIRENT_BYTES      64u
#define UOS_VFS_NAME_BYTES        24u
#define UOS_VFS_MAX_EXTENTS       8u

#define UOS_VFS_TYPE_UNUSED       0u
#define UOS_VFS_TYPE_FILE         1u
#define UOS_VFS_TYPE_APP          2u
#define UOS_VFS_FLAG_READONLY     0x01u
#define UOS_VFS_FLAG_SYSTEM       0x02u

/* Packed on-disk little-endian definitions. Do not use sizeof() as a block
 * writer; the host image builder writes fields explicitly. */
typedef struct __attribute__((packed)) {
    uint8_t magic[UOS_VFS_MAGIC_BYTES];
    uint8_t version;
    uint8_t block_shift;       /* 12 => 4096 bytes */
    uint16_t root_entries;
    uint16_t total_blocks;
    uint16_t bitmap_block;
    uint16_t root_block;
    uint16_t root_blocks;
    uint16_t data_block;
    uint32_t image_bytes;
    uint32_t generation;
    uint32_t header_crc32;
} UosVfsSuper;

typedef struct __attribute__((packed)) {
    uint16_t start_block;
    uint16_t block_count;
} UosVfsExtent;

typedef struct __attribute__((packed)) {
    uint8_t type;
    uint8_t flags;
    uint8_t name_len;
    uint8_t extent_count;
    uint32_t size;
    char name[UOS_VFS_NAME_BYTES];
    UosVfsExtent extent[UOS_VFS_MAX_EXTENTS];
} UosVfsDirEnt;

typedef char UosVfsDirEntIs64[(sizeof(UosVfsDirEnt)==UOS_VFS_DIRENT_BYTES)?1:-1];
