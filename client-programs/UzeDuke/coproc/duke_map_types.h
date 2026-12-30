/*
 * duke_map_types.h - Shared binary map pack format (UZDKPAK1 / UZEDUKE.DAT)
 *                    supporting both Build-engine E1L1 (doors, elevators, SE7
 *                    transporter, mirrors, security cameras, viewscreens) and
 *                    bonus Doom deathmatch arenas.
 */
#ifndef UZEDUKE_MAP_TYPES_H
#define UZEDUKE_MAP_TYPES_H

#include <stdint.h>

#define DUKE_PACK_MAGIC_0  'U'
#define DUKE_PACK_MAGIC_1  'Z'
#define DUKE_PACK_MAGIC_2  'D'
#define DUKE_PACK_MAGIC_3  'K'

#define DUKE_MAX_MAPS        12u
#define DUKE_MAX_TRACKS      8u
#define DUKE_MAX_SECTORS     220u
#define DUKE_MAX_DOORS       16u
#define DUKE_MAX_LIFTS       6u
#define DUKE_MAX_PICKUPS     32u
#define DUKE_MAX_TRANSPORTS  4u
#define DUKE_MAX_MIRRORS     4u
#define DUKE_MAX_CAMERAS     8u
#define DUKE_MAX_VIEWSCREENS 8u

typedef struct __attribute__((packed)) {
    char     magic[8];     /* "UZDKPAK1" */
    uint16_t map_count;
    uint16_t music_count;
    uint32_t total_bytes;
} DukePackHeader; /* 16 B */

typedef struct __attribute__((packed)) {
    char     code[8];      /* e.g. "E1L1\0..." */
    char     title[16];    /* e.g. "HOLLYWOOD\0..." */
    uint32_t offset;       /* byte offset of DukeMapHeader in UZEDUKE.DAT */
    uint32_t size;         /* total map blob bytes */
} DukePackEntry; /* 32 B */

typedef struct __attribute__((packed)) {
    uint32_t offset;       /* byte offset of 4-bit IMA ADPCM stream in UZEDUKE.DAT */
    uint32_t size;         /* byte length (<= 65536) */
    uint8_t  div;          /* 15734 / div Hz (3 => 5245 Hz) */
    uint8_t  pad[7];
} DukeMusicEntry; /* 16 B */

/* Collision edge in SPI RAM: 9 bytes */
typedef struct __attribute__((packed)) {
    int16_t x0, y0, x1, y1;
    uint8_t tag;           /* 0xFF=solid, 0..23=door, 0x80+lift=lift, 0xFE=mirror */
} DukeColEdge; /* 9 B */

/* Door config: 4 bytes */
typedef struct __attribute__((packed)) {
    uint8_t sector;        /* render sector index (0..254) */
    int8_t  floor_z;       /* compact Z (world Z = z << z_shift) */
    int8_t  closed_z;
    int8_t  open_z;
} DukeDoorCfg; /* 4 B */

/* Door / lift trigger segment: 9 bytes */
typedef struct __attribute__((packed)) {
    int16_t x0, y0, x1, y1;
    uint8_t id;            /* door or lift index (or bitmask for Build multi-leaf doors) */
} DukeTrigEdge; /* 9 B */

/* Lift / floor elevator config: 4 bytes */
typedef struct __attribute__((packed)) {
    uint8_t sector;        /* render sector index (0..254) */
    int8_t  bottom_z;
    int8_t  top_z;
    uint8_t flags;         /* bit 0: toggle elevator (Build lotag 17), else auto-return */
} DukeLiftCfg; /* 4 B */

/* Pickup spawn: 6 bytes */
typedef struct __attribute__((packed)) {
    int16_t x, y;
    uint8_t kind;          /* 0..15 */
    uint8_t flags;
} DukePickupCfg; /* 6 B */

/* Deathmatch spawn: 5 bytes */
typedef struct __attribute__((packed)) {
    int16_t x, y;
    uint8_t angle8;        /* 0..255 -> yaw = angle8 << 8 */
} DukeDmStart; /* 5 B */

/* Build SE7 silent shaft transporter: 8 bytes */
typedef struct __attribute__((packed)) {
    int16_t x, y, z;       /* world coordinates */
    uint8_t pair;          /* destination transport index */
    uint8_t can_enter;     /* 1 = entry shaft (one-way in E1L1), 0 = exit only */
} DukeTransportCfg; /* 8 B */

/* Build mirror plane: 10 bytes */
typedef struct __attribute__((packed)) {
    int16_t x1, y1, x2, y2;
    uint8_t axis;          /* bit 7 = positive source side, bits 0..6: 0=Y-plane, 1=X-plane */
    uint8_t pad;
} DukeMirrorCfg; /* 10 B */

/* Build security camera viewpoint: 8 bytes */
typedef struct __attribute__((packed)) {
    int16_t  x, y, z;
    uint16_t yaw;          /* 0..65535 CCW */
} DukeCameraCfg; /* 8 B */

/* Build viewscreen terminal location: 4 bytes */
typedef struct __attribute__((packed)) {
    int16_t x, y;
} DukeViewscreenCfg; /* 4 B */

/* Map header stored at SPIRAM_MAP_BASE (100 bytes) */
typedef struct __attribute__((packed)) {
    char     code[8];
    char     title[16];
    uint16_t vert_count;
    uint16_t node_count;
    uint16_t leaf_count;
    uint16_t seg_count;
    uint16_t bsp_root;
    uint16_t col_edge_count;
    uint16_t door_trig_count;
    uint16_t lift_trig_count;
    uint8_t  sector_count;
    uint8_t  door_count;
    uint8_t  lift_count;
    uint8_t  pickup_count;
    uint8_t  dm_start_count;
    uint8_t  transport_count;
    uint8_t  mirror_count;
    uint8_t  camera_count;
    uint8_t  viewscreen_count;
    uint8_t  music_track;
    uint8_t  z_shift;
    uint8_t  flags;        /* bit 0: Build map (E1L1), bit 1: dark L.A. night theme */
    int16_t  spawn_x;
    int16_t  spawn_y;
    uint16_t spawn_yaw;
    uint16_t reserved;
    /* Byte offsets relative to SPIRAM_MAP_BASE */
    uint16_t ofs_verts;
    uint16_t ofs_nodes;
    uint16_t ofs_leaf_ofs;
    uint16_t ofs_leaf_sec;
    uint16_t ofs_segs;
    uint16_t ofs_sectors;
    uint16_t ofs_sec_hurt;
    uint16_t ofs_col_edges;
    uint16_t ofs_doors;
    uint16_t ofs_door_trigs;
    uint16_t ofs_lifts;
    uint16_t ofs_lift_trigs;
    uint16_t ofs_pickups;
    uint16_t ofs_dm_starts;
    uint16_t ofs_transports;
    uint16_t ofs_mirrors;
    uint16_t ofs_cameras;
    uint16_t ofs_viewscreens;
    uint16_t total_blob_bytes;
    uint16_t geom_arena_bytes; /* verts + nodes + leaves + segs + sectors */
} DukeMapHeader; /* 100 B */

/* Pickup kinds */
enum {
    PICKUP_SHOTGUN  = 0,
    PICKUP_CHAINGUN = 1,
    PICKUP_ROCKET   = 2,
    PICKUP_PLASMA   = 3,
    PICKUP_RAIL     = 4,
    PICKUP_SHELLS   = 5,
    PICKUP_BULLETS  = 6,
    PICKUP_ROCKETS  = 7,
    PICKUP_CELLS    = 8,
    PICKUP_STIM     = 9,
    PICKUP_MEDI     = 10,
    PICKUP_ARMOR    = 11,
    PICKUP_MEGA     = 12,
    PICKUP_JETPACK  = 13,
    PICKUP_MEDIPACK = 14
};

#endif /* UZEDUKE_MAP_TYPES_H */
