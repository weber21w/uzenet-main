/*
 * doom_map_types.h - Binary UZEDOOM.DAT map pack structures & SPI RAM layout.
 *
 * Maps are loaded from SD card (UZEDOOM.DAT or UZFILES1 trailer in UZEDOOM.UZE)
 * into 128 KiB SPI RAM at SPIRAM_MAP_BASE (0x04000..0x0BFFF) and streamed to
 * the ESP8266 coprocessor RAM arena on level load (zero ESP8266 flash writes!).
 */
#ifndef UZEDOOM_MAP_TYPES_H
#define UZEDOOM_MAP_TYPES_H

#include <stdint.h>

#define UZ_MAX_MAPS       24u
#define UZ_MAX_TRACKS     16u
#define UZ_MAX_DOORS      24u
#define UZ_MAX_LIFTS       8u
#define UZ_MAX_PICKUPS    80u

/* SPI RAM layout (128 KiB = 0x00000..0x1FFFF):
 *   0x00000..0x0293F : FB0 (160x132 4bpp = 10,560 B)
 *   0x02A00..0x0533F : FB1 (160x132 4bpp = 10,560 B)
 *   0x05400..0x056FF : UZEDOOM.DAT map directory cache (24 * 32 B = 768 B)
 *   0x05700..0x057BF : UZEDOOM.DAT music directory cache (16 * 12 B = 192 B)
 *   0x05800..0x058FF : UZEDOOM.DAT asset directory cache (6 * 8 B = 48 B)
 *   0x05C00..0x0CBFF : Active UzMapBlob (up to 28 KiB; largest E1M7 = 26,083 B)
 *   0x0CC00..0x197FF : Active Freedoom IMA ADPCM music loop (up to 51 KiB = 20 s!)
 *   0x19800..0x1CFFF : All 15 Freedoom IMA ADPCM SFX (sfx.bin, up to 14 KiB)
 *   0x1D000..0x1FFFF : All 8 weapons x 4 anim frames 4bpp (weapons.bin, 12 KiB) */
#define SPIRAM_DIR_BASE       0x05400UL
#define SPIRAM_MUS_DIR_BASE   0x05700UL
#define SPIRAM_ASSET_DIR_BASE 0x05800UL
#define SPIRAM_MAP_BASE       0x05C00UL
#define SPIRAM_MUSIC_BASE   0x0CC00UL
#define SPIRAM_MUSIC_MAX    52224UL
#define SPIRAM_SFX_BASE     0x19800UL
#define SPIRAM_SFX_MAX      14336UL
#define SPIRAM_WEAPONS_BASE 0x1D000UL
#define SPIRAM_WEAPONS_MAX  12288UL

enum {
    UZ_ASSET_TEX     = 0,
    UZ_ASSET_FLATS   = 1,
    UZ_ASSET_SKY     = 2,
    UZ_ASSET_PAL     = 3,
    UZ_ASSET_WEAPONS = 4,
    UZ_ASSET_SFX     = 5,
    UZ_ASSET_COUNT   = 6
};

typedef struct __attribute__((packed)) {
    uint32_t offset;
    uint32_t size;
} UzAssetEntry;

typedef struct __attribute__((packed)) {
    char     magic[8];     /* "UZDMPAK2" */
    uint16_t map_count;
    uint16_t flags;        /* low byte = music track count */
    uint32_t total_bytes;
} UzPackHeader;

typedef struct __attribute__((packed)) {
    char     code[8];      /* e.g. "E1M1" */
    char     title[16];    /* e.g. "HANGAR" */
    uint32_t offset;       /* byte offset inside UZEDOOM.DAT */
    uint32_t size;         /* byte size of UzMapBlob */
} UzPackEntry;

typedef struct __attribute__((packed)) {
    uint32_t offset;       /* byte offset inside UZEDOOM.DAT */
    uint32_t size;         /* byte size of IMA ADPCM music loop (<= 81,920 B) */
    uint8_t  div;          /* PWM divider: 2 = 7,867 Hz, 3 = 5,244 Hz */
    uint8_t  reserved[3];
} UzMusicEntry;

typedef struct __attribute__((packed)) {
    char     code[8];
    char     title[16];
    int16_t  spawn_x;
    int16_t  spawn_y;
    uint16_t spawn_yaw;
    uint16_t bsp_root;
    uint16_t vert_count;
    uint16_t node_count;
    uint16_t leaf_count;
    uint16_t seg_count;
    uint8_t  sector_count;
    uint8_t  z_shift;
    uint16_t col_edge_count;
    uint8_t  door_count;
    uint8_t  door_trig_count;
    uint8_t  lift_count;
    uint8_t  lift_trig_count;
    uint8_t  pickup_count;
    uint8_t  dm_start_count;
    uint8_t  music_track;
    uint8_t  reserved;
    uint16_t off_verts;
    uint16_t off_nodes;
    uint16_t off_leaf_ofs;
    uint16_t off_leaf_sec;
    uint16_t off_segs;
    uint16_t off_sectors;
    uint16_t off_sec_hurt;
    uint16_t off_col_edges;
    uint16_t off_doors;
    uint16_t off_door_trigs;
    uint16_t off_lifts;
    uint16_t off_lift_trigs;
    uint16_t off_pickups;
    uint16_t off_dm_starts;
} UzMapHeader;

typedef struct __attribute__((packed)) { int16_t x, y; } UzVert;
typedef struct __attribute__((packed)) { int16_t x, y; int8_t dx, dy; uint8_t c0_lo, c1_lo, c_hi; } UzNode9;
typedef struct __attribute__((packed)) { uint8_t v0_lo, v1_lo, v_hi_flags, front_sec, back_sec, material; } UzSeg6;
typedef struct __attribute__((packed)) { int8_t floor_z, ceil_z; uint8_t fc_mat, light_flags; } UzSec4;
typedef struct __attribute__((packed)) { int16_t x0, y0, x1, y1; uint8_t door; } UzColEdge9;
typedef struct __attribute__((packed)) { int8_t floor_z, closed_z, opened_z; uint8_t sector; } UzDoorDef;
typedef struct __attribute__((packed)) { int16_t x0, y0, x1, y1; uint8_t id; } UzMoverTrig9;
typedef struct __attribute__((packed)) { int8_t top_z, bot_z; uint8_t sector, flags; } UzLiftDef;
typedef struct __attribute__((packed)) { int16_t x, y; uint8_t kind, sector; } UzPickupDef;
typedef struct __attribute__((packed)) { int16_t x, y; uint8_t angle8; } UzDmStart;

/* Shared 592-byte scratch buffer (owned by coproc_link.c; reused safely by HUD, SD, and map chunks!) */
extern uint8_t g_shared_scratch[592];

#endif /* UZEDOOM_MAP_TYPES_H */
