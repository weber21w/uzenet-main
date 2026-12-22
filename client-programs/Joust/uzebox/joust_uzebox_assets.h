#ifndef JOUST_UZEBOX_ASSETS_H
#define JOUST_UZEBOX_ASSETS_H

#include "joust7800_view.h"
#include "joust_uzebox_backend.h"

#define JOUST_UZEBOX_ASSET_BANK_BG 0u
#define JOUST_UZEBOX_ASSET_BANK_ACTORS 1u
#define JOUST_UZEBOX_ASSET_BANK_RIDERS_EGGS 2u
#define JOUST_UZEBOX_ASSET_BANK_LARGE_EFFECTS 3u
#define JOUST_UZEBOX_ASSET_BANK_HUD 4u
#define JOUST_UZEBOX_ASSET_BANK_COUNT 5u

#define JOUST_UZEBOX_ASSET_FLAG_NONE 0x00u
#define JOUST_UZEBOX_ASSET_FLAG_SOLID 0x01u
#define JOUST_UZEBOX_ASSET_FLAG_ANIMATED 0x02u
#define JOUST_UZEBOX_ASSET_FLAG_ACTOR 0x04u
#define JOUST_UZEBOX_ASSET_FLAG_EFFECT 0x08u
#define JOUST_UZEBOX_ASSET_FLAG_HUD 0x10u

#define JOUST_UZEBOX_PALETTE_BG 0u
#define JOUST_UZEBOX_PALETTE_LAVA 1u
#define JOUST_UZEBOX_PALETTE_PLAYER0 2u
#define JOUST_UZEBOX_PALETTE_PLAYER1 3u
#define JOUST_UZEBOX_PALETTE_ENEMY_RED 4u
#define JOUST_UZEBOX_PALETTE_ENEMY_GRAY 5u
#define JOUST_UZEBOX_PALETTE_ENEMY_BLUE 6u
#define JOUST_UZEBOX_PALETTE_EFFECT 7u

#define JOUST_UZEBOX_INVALID_TILE 0xFFu

#define JOUST_UZEBOX_TILE_ASSET_COUNT 9u
#define JOUST_UZEBOX_SPRITE_ASSET_COUNT 20u

typedef struct JoustUzeboxTileAsset {
	u8 view_tile_id;
	u8 tile_bank;
	u8 tile_id;
	u8 palette;
	u8 flags;
} JoustUzeboxTileAsset;

typedef struct JoustUzeboxSpriteAsset {
#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO)
	u8 sprite_id;
#endif
	u8 view_tile_start;
#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO)
	u8 view_tile_count;
#endif
	u8 tile_bank;
	u8 tile_start;
	u8 frame_stride;

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO)
	u8 cell_columns;
	u8 cell_rows;
	u8 palette;
	u8 flags;
#endif
} JoustUzeboxSpriteAsset;

const JoustUzeboxTileAsset *JoustUzebox_FindTileAsset(u8 view_tile_id);
const JoustUzeboxSpriteAsset *JoustUzebox_FindSpriteAssetBySpriteId(u8 sprite_id);
const JoustUzeboxSpriteAsset *JoustUzebox_FindSpriteAssetByViewTile(u8 view_tile_id);
const JoustUzeboxTileAsset *JoustUzebox_GetTileAssetTable(u8 *count_out);
const JoustUzeboxSpriteAsset *JoustUzebox_GetSpriteAssetTable(u8 *count_out);
u8 JoustUzebox_MapViewSpriteTileBank(u8 view_tile);
u8 JoustUzebox_MapSpriteTile(u8 sprite_id, u8 view_tile);
u8 JoustUzebox_MapSpriteTileBank(u8 sprite_id, u8 view_tile);
u8 JoustUzebox_ValidateAssetManifest(void);
bool JoustUzebox_LoadSpriteAsset(u8 sprite_id, JoustUzeboxSpriteAsset *out);
#if defined(__AVR__) && JOUST_NATIVE_VIDEO
uint32_t JoustUzebox_SpriteDescriptor(u8 sprite_id);
#endif

#endif
