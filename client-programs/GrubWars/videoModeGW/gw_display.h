#pragma once

/* GrubWars 160x208 16-color 4bpp 2D hardware-scrolling SPI-RAM display:
 *   - Top HUD:        160 x 24  (fixed)        @ Bank 0 0x0000 ( 1,920 B, stride  80)
 *   - Bottom HUD:     160 x 24  (fixed)        @ Bank 0 0x0800 ( 1,920 B, stride  80)
 *   - Live Playfield: 432 x 240 (2D scrolling) @ Bank 0 0x1000 (51,840 B, stride 216)
 *   - Clean Terrain:  432 x 240 (mirror)       @ Bank 1 0x0000 (51,840 B, stride 216)
 *   - 1-bit Mask:     432 x 240 (solid/air)    @ Bank 1 0xCA80 (12,960 B, stride  54)
 *   - ProcGen Temp:   736 B scratch            @ Bank 1 0xFD20 (   736 B)
 */
#define GW_VIEW_W          160
#define GW_VIEW_H          208
#define GW_TOP_H           24
#define GW_FIELD_Y         24
#define GW_FIELD_H         160
#define GW_BOT_Y           184
#define GW_BOT_H           24

#define GW_WORLD_W         432
#define GW_WORLD_H         240
#define GW_HUD_STRIDE      80
#define GW_WORLD_STRIDE    216
#define GW_MASK_STRIDE     54

#define GW_TOP_ADDR        0x0000u
#define GW_BOT_ADDR        0x0800u
#define GW_FIELD_ADDR      0x1000u
#define GW_CLEAN_ADDR      0x0000u
#define GW_MASK_ADDR       0xCA80u
#define GW_PROC_ADDR       0xFD20u

#define GW_WORLD_BYTES     (GW_WORLD_STRIDE * GW_WORLD_H)
#define GW_MASK_BYTES      (GW_MASK_STRIDE * GW_WORLD_H)
#define GW_MAX_CAM_X       (GW_WORLD_W - GW_VIEW_W)
#define GW_MAX_CAM_Y       (GW_WORLD_H - GW_FIELD_H)
#define GW_MAX_CAM_X_BYTES (GW_MAX_CAM_X >> 1)
#define GW_WATER_INIT_Y    226u

/* Compatibility aliases for UOS kernel / uos_spi */
#define COLECO_FB_W        GW_VIEW_W
#define COLECO_FB_H        GW_VIEW_H
#define COLECO_FB_STRIDE   GW_HUD_STRIDE
#define UZEOS_SCREEN_W     GW_VIEW_W
#define UZEOS_SCREEN_H     GW_VIEW_H
#define UZEOS_FB_STRIDE    GW_HUD_STRIDE
#define UZEOS_FB_BYTES     (GW_HUD_STRIDE * GW_VIEW_H)

/* Semantic 16-color palette indices */
#define COL_SKY_TOP        0
#define COL_BLACK          1
#define COL_WHITE          2
#define COL_GRUB_PINK      3
#define COL_RED            4
#define COL_ORANGE         5
#define COL_YELLOW         6
#define COL_STEEL          7
#define COL_TERR_TOP       8
#define COL_TERR_MID       9
#define COL_TERR_DEEP      10
#define COL_TERR_ACCENT    11
#define COL_SKY_MID        12
#define COL_WATER          13
#define COL_BLUE           14
#define COL_GREEN          15
