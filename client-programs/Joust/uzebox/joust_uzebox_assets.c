#include "joust_uzebox_assets.h"
#include "joust7800_flash.h"
#include <string.h>

#if defined(__AVR__) && JOUST_NATIVE_VIDEO
#define JOUST_ASSET_TABLE_FLASH JOUST_FLASH
#elif JOUST_NATIVE_VIDEO
#define JOUST_ASSET_TABLE_FLASH JOUST_FLASH
#else
#define JOUST_ASSET_TABLE_FLASH
#endif

#if !JOUST_NATIVE_VIDEO
static const JoustUzeboxTileAsset TileAssets[JOUST_UZEBOX_TILE_ASSET_COUNT] = {
	{ JoustViewTile_Empty, JOUST_UZEBOX_ASSET_BANK_BG, JOUST_UZEBOX_TILE_EMPTY, JOUST_UZEBOX_PALETTE_BG, JOUST_UZEBOX_ASSET_FLAG_NONE },
	{ JoustViewTile_Platform, JOUST_UZEBOX_ASSET_BANK_BG, JOUST_UZEBOX_TILE_PLATFORM, JOUST_UZEBOX_PALETTE_BG, JOUST_UZEBOX_ASSET_FLAG_SOLID },
	{ JoustViewTile_PlatformDissolving, JOUST_UZEBOX_ASSET_BANK_BG, JOUST_UZEBOX_TILE_PLATFORM_DISSOLVE, JOUST_UZEBOX_PALETTE_BG, JOUST_UZEBOX_ASSET_FLAG_SOLID | JOUST_UZEBOX_ASSET_FLAG_ANIMATED },
	{ JoustViewTile_Bridge, JOUST_UZEBOX_ASSET_BANK_BG, JOUST_UZEBOX_TILE_BRIDGE, JOUST_UZEBOX_PALETTE_BG, JOUST_UZEBOX_ASSET_FLAG_SOLID },
	{ JoustViewTile_Lava, JOUST_UZEBOX_ASSET_BANK_BG, JOUST_UZEBOX_TILE_LAVA, JOUST_UZEBOX_PALETTE_LAVA, JOUST_UZEBOX_ASSET_FLAG_ANIMATED },
	{ JoustViewTile_HudText, JOUST_UZEBOX_ASSET_BANK_BG, JOUST_UZEBOX_TILE_HUD_TEXT, JOUST_UZEBOX_PALETTE_BG, JOUST_UZEBOX_ASSET_FLAG_HUD },
	{ JoustViewTile_MessageText, JOUST_UZEBOX_ASSET_BANK_BG, JOUST_UZEBOX_TILE_MESSAGE_TEXT, JOUST_UZEBOX_PALETTE_BG, JOUST_UZEBOX_ASSET_FLAG_HUD },
	{ JoustViewTile_PlatformSpawn, JOUST_UZEBOX_ASSET_BANK_BG, JOUST_UZEBOX_TILE_PLATFORM_SPAWN, JOUST_UZEBOX_PALETTE_BG, JOUST_UZEBOX_ASSET_FLAG_SOLID | JOUST_UZEBOX_ASSET_FLAG_ANIMATED },
	{ JoustViewTile_LavaBridgeGap, JOUST_UZEBOX_ASSET_BANK_BG, JOUST_UZEBOX_TILE_LAVA_BRIDGE_GAP, JOUST_UZEBOX_PALETTE_LAVA, JOUST_UZEBOX_ASSET_FLAG_ANIMATED }
};
#endif

#if defined(__AVR__) && JOUST_NATIVE_VIDEO
#define SPRITE_ASSET(id,start,count,bank,tile,stride,cols,rows,pal,flags) {start,bank,((bank)==JOUST_UZEBOX_ASSET_BANK_ACTORS && (tile)>=0x60u?0x60u:(tile)),stride}
#else
#define SPRITE_ASSET(id,start,count,bank,tile,stride,cols,rows,pal,flags) {id,start,count,bank,tile,stride,cols,rows,pal,flags}
#endif
static const JoustUzeboxSpriteAsset SpriteAssets[JOUST_UZEBOX_SPRITE_ASSET_COUNT] JOUST_ASSET_TABLE_FLASH = {
	SPRITE_ASSET(JoustViewSpriteId_Player0Bird, 0x20u, 8u, JOUST_UZEBOX_ASSET_BANK_ACTORS, 0x20u, 4u, 2u, 2u, JOUST_UZEBOX_PALETTE_PLAYER0, JOUST_UZEBOX_ASSET_FLAG_ACTOR | JOUST_UZEBOX_ASSET_FLAG_ANIMATED),
	SPRITE_ASSET(JoustViewSpriteId_Player1Bird, 0x28u, 8u, JOUST_UZEBOX_ASSET_BANK_ACTORS, 0x40u, 4u, 2u, 2u, JOUST_UZEBOX_PALETTE_PLAYER1, JOUST_UZEBOX_ASSET_FLAG_ACTOR | JOUST_UZEBOX_ASSET_FLAG_ANIMATED),
	SPRITE_ASSET(JoustViewSpriteId_Player0Rider, 0x40u, 8u, JOUST_UZEBOX_ASSET_BANK_RIDERS_EGGS, 0x20u, 1u, 1u, 1u, JOUST_UZEBOX_PALETTE_PLAYER0, JOUST_UZEBOX_ASSET_FLAG_ACTOR),
	SPRITE_ASSET(JoustViewSpriteId_Player1Rider, 0x40u, 8u, JOUST_UZEBOX_ASSET_BANK_RIDERS_EGGS, 0x28u, 1u, 1u, 1u, JOUST_UZEBOX_PALETTE_PLAYER1, JOUST_UZEBOX_ASSET_FLAG_ACTOR),
	SPRITE_ASSET(JoustViewSpriteId_BounderBird, 0x30u, 8u, JOUST_UZEBOX_ASSET_BANK_ACTORS, 0x60u, 4u, 2u, 2u, JOUST_UZEBOX_PALETTE_ENEMY_RED, JOUST_UZEBOX_ASSET_FLAG_ACTOR | JOUST_UZEBOX_ASSET_FLAG_ANIMATED),
	SPRITE_ASSET(JoustViewSpriteId_HunterBird, 0x38u, 8u, JOUST_UZEBOX_ASSET_BANK_ACTORS, 0x80u, 4u, 2u, 2u, JOUST_UZEBOX_PALETTE_ENEMY_GRAY, JOUST_UZEBOX_ASSET_FLAG_ACTOR | JOUST_UZEBOX_ASSET_FLAG_ANIMATED),
	SPRITE_ASSET(JoustViewSpriteId_ShadowLordBird, 0x40u, 8u, JOUST_UZEBOX_ASSET_BANK_ACTORS, 0xA0u, 4u, 2u, 2u, JOUST_UZEBOX_PALETTE_ENEMY_BLUE, JOUST_UZEBOX_ASSET_FLAG_ACTOR | JOUST_UZEBOX_ASSET_FLAG_ANIMATED),
	SPRITE_ASSET(JoustViewSpriteId_EnemyRider, 0x40u, 16u, JOUST_UZEBOX_ASSET_BANK_RIDERS_EGGS, 0x30u, 1u, 1u, 1u, JOUST_UZEBOX_PALETTE_ENEMY_RED, JOUST_UZEBOX_ASSET_FLAG_ACTOR),
	SPRITE_ASSET(JoustViewSpriteId_Egg, 0x50u, 2u, JOUST_UZEBOX_ASSET_BANK_RIDERS_EGGS, 0x40u, 1u, 1u, 1u, JOUST_UZEBOX_PALETTE_BG, JOUST_UZEBOX_ASSET_FLAG_ACTOR | JOUST_UZEBOX_ASSET_FLAG_ANIMATED),
	SPRITE_ASSET(JoustViewSpriteId_HatchingEgg, 0x52u, 2u, JOUST_UZEBOX_ASSET_BANK_RIDERS_EGGS, 0x44u, 1u, 1u, 1u, JOUST_UZEBOX_PALETTE_BG, JOUST_UZEBOX_ASSET_FLAG_ACTOR | JOUST_UZEBOX_ASSET_FLAG_ANIMATED),
	SPRITE_ASSET(JoustViewSpriteId_EggRider, 0x48u, 8u, JOUST_UZEBOX_ASSET_BANK_RIDERS_EGGS, 0x50u, 1u, 1u, 1u, JOUST_UZEBOX_PALETTE_ENEMY_RED, JOUST_UZEBOX_ASSET_FLAG_ACTOR),
	SPRITE_ASSET(JoustViewSpriteId_Pterry, 0x60u, 12u, JOUST_UZEBOX_ASSET_BANK_LARGE_EFFECTS, 0x20u, 4u, 2u, 2u, JOUST_UZEBOX_PALETTE_EFFECT, JOUST_UZEBOX_ASSET_FLAG_ACTOR | JOUST_UZEBOX_ASSET_FLAG_ANIMATED),
	SPRITE_ASSET(JoustViewSpriteId_Troll, 0x70u, 4u, JOUST_UZEBOX_ASSET_BANK_LARGE_EFFECTS, 0x50u, 4u, 2u, 2u, JOUST_UZEBOX_PALETTE_LAVA, JOUST_UZEBOX_ASSET_FLAG_ACTOR | JOUST_UZEBOX_ASSET_FLAG_ANIMATED),
	SPRITE_ASSET(JoustViewSpriteId_PlayerExplosion, 0x80u, 4u, JOUST_UZEBOX_ASSET_BANK_LARGE_EFFECTS, 0x60u, 1u, 1u, 1u, JOUST_UZEBOX_PALETTE_EFFECT, JOUST_UZEBOX_ASSET_FLAG_EFFECT | JOUST_UZEBOX_ASSET_FLAG_ANIMATED),
	SPRITE_ASSET(JoustViewSpriteId_PlatformDissolveParticle, 0x90u, 2u, JOUST_UZEBOX_ASSET_BANK_LARGE_EFFECTS, 0x64u, 2u, 2u, 1u, JOUST_UZEBOX_PALETTE_EFFECT, JOUST_UZEBOX_ASSET_FLAG_EFFECT | JOUST_UZEBOX_ASSET_FLAG_ANIMATED),
	SPRITE_ASSET(JoustViewSpriteId_ScorePopup, 0xA0u, JOUST_VIEW_SCORE_POPUP_VARIANT_COUNT, JOUST_UZEBOX_ASSET_BANK_HUD, 0x20u, 2u, 2u, 1u, JOUST_UZEBOX_PALETTE_BG, JOUST_UZEBOX_ASSET_FLAG_HUD | JOUST_UZEBOX_ASSET_FLAG_ANIMATED),
	SPRITE_ASSET(JoustViewSpriteId_Flame, JOUST_VIEW_SPRITE_FLAME_BASE, 14u, JOUST_UZEBOX_ASSET_BANK_HUD, 1u, 2u, 1u, 2u, JOUST_UZEBOX_PALETTE_LAVA, JOUST_UZEBOX_ASSET_FLAG_EFFECT | JOUST_UZEBOX_ASSET_FLAG_ANIMATED),
	SPRITE_ASSET(JoustViewSpriteId_SpawnFeet, 0xC0u, 3u, JOUST_UZEBOX_ASSET_BANK_RIDERS_EGGS, 0x58u, 1u, 1u, 1u, JOUST_UZEBOX_PALETTE_BG, JOUST_UZEBOX_ASSET_FLAG_ACTOR),
	SPRITE_ASSET(JoustViewSpriteId_EggShell,0xD0u,1u,JOUST_UZEBOX_ASSET_BANK_RIDERS_EGGS,0x42u,1u,1u,1u,JOUST_UZEBOX_PALETTE_BG,JOUST_UZEBOX_ASSET_FLAG_ACTOR),
	SPRITE_ASSET(JoustViewSpriteId_LavaSparkle,0xD1u,6u,JOUST_UZEBOX_ASSET_BANK_HUD,44u,1u,1u,1u,JOUST_UZEBOX_PALETTE_LAVA,JOUST_UZEBOX_ASSET_FLAG_EFFECT)
};

#undef SPRITE_ASSET

#if defined(__AVR__) && JOUST_NATIVE_VIDEO
typedef char native_sprite_descriptor_size[(sizeof(JoustUzeboxSpriteAsset)==4)?1:-1];
/* Return the four-byte native descriptor in AVR registers, avoiding a
 * caller-stack temporary and memcpy_P in the admission hot path. */
uint32_t JoustUzebox_SpriteDescriptor(u8 sprite_id)
{
	u8 index;
	if(sprite_id>=0x10u && sprite_id<=0x13u)index=sprite_id-0x10u;
	else if(sprite_id>=0x20u && sprite_id<=0x23u)index=sprite_id-0x20u+4u;
	else if(sprite_id>=0x30u && sprite_id<=0x32u)index=sprite_id-0x30u+8u;
	else if(sprite_id>=0x40u && sprite_id<=0x80u && !(sprite_id&15u))index=(sprite_id>>4u)+7u;
	else if(sprite_id==JoustViewSpriteId_Flame)index=16u;
	else if(sprite_id==JoustViewSpriteId_SpawnFeet)index=17u;
	else if(sprite_id==JoustViewSpriteId_EggShell)index=18u;
	else if(sprite_id==JoustViewSpriteId_LavaSparkle)index=19u;
	else return 0;
	return pgm_read_dword(&SpriteAssets[index]);
}
#endif
bool JoustUzebox_LoadSpriteAsset(u8 sprite_id, JoustUzeboxSpriteAsset *out)
{
	if(out == NULL){ return false; }
#if defined(__AVR__) && JOUST_NATIVE_VIDEO
	uint32_t descriptor=JoustUzebox_SpriteDescriptor(sprite_id);
	if(!descriptor)return false;
	memcpy(out,&descriptor,sizeof(*out));
	return true;
#else
	for(u8 i = 0u; i < JOUST_UZEBOX_SPRITE_ASSET_COUNT; i++){
#if defined(__AVR__) && JOUST_NATIVE_VIDEO
		if(pgm_read_byte(&SpriteAssets[i].sprite_id) == sprite_id){
			memcpy_P(out, &SpriteAssets[i], sizeof(*out));
#else
		if(SpriteAssets[i].sprite_id == sprite_id){
			*out = SpriteAssets[i];
#endif
			return true;
		}
	}
	return false;
#endif
}

#if !JOUST_NATIVE_VIDEO
const JoustUzeboxTileAsset *JoustUzebox_FindTileAsset(u8 view_tile_id)
{
	u8 i;

	for(i = 0u; i < JOUST_UZEBOX_TILE_ASSET_COUNT; i++){
		if(TileAssets[i].view_tile_id == view_tile_id){
			return &TileAssets[i];
		}
	}
	return &TileAssets[0];
}

const JoustUzeboxSpriteAsset *JoustUzebox_FindSpriteAssetBySpriteId(u8 sprite_id)
{
	u8 i;

	for(i = 0u; i < JOUST_UZEBOX_SPRITE_ASSET_COUNT; i++){
		if(SpriteAssets[i].sprite_id == sprite_id){
			return &SpriteAssets[i];
		}
	}
	return NULL;
}

const JoustUzeboxSpriteAsset *JoustUzebox_FindSpriteAssetByViewTile(u8 view_tile_id)
{
	u8 i;

	for(i = 0u; i < JOUST_UZEBOX_SPRITE_ASSET_COUNT; i++){
		u8 start = SpriteAssets[i].view_tile_start;
		u8 end = (u8)(start + SpriteAssets[i].view_tile_count);
		if(view_tile_id >= start && view_tile_id < end){
			return &SpriteAssets[i];
		}
	}
	return NULL;
}

const JoustUzeboxTileAsset *JoustUzebox_GetTileAssetTable(u8 *count_out)
{
	if(count_out != NULL){
		*count_out = JOUST_UZEBOX_TILE_ASSET_COUNT;
	}
	return TileAssets;
}

const JoustUzeboxSpriteAsset *JoustUzebox_GetSpriteAssetTable(u8 *count_out)
{
	if(count_out != NULL){
		*count_out = JOUST_UZEBOX_SPRITE_ASSET_COUNT;
	}
	return SpriteAssets;
}

u8 JoustUzebox_MapViewSpriteTileBank(u8 view_tile)
{
	const JoustUzeboxSpriteAsset *asset = JoustUzebox_FindSpriteAssetByViewTile(view_tile);

	if(asset == NULL){
		return JOUST_UZEBOX_ASSET_BANK_ACTORS;
	}
	return asset->tile_bank;
}

u8 JoustUzebox_MapSpriteTile(u8 sprite_id, u8 view_tile)
{
	const JoustUzeboxSpriteAsset *asset = JoustUzebox_FindSpriteAssetBySpriteId(sprite_id);
	u8 frame;

	if(asset == NULL){
		return JOUST_UZEBOX_INVALID_TILE;
	}
	if(view_tile < asset->view_tile_start || view_tile >= (u8)(asset->view_tile_start + asset->view_tile_count)){
		frame = 0u;
	}else{
		frame = (u8)(view_tile - asset->view_tile_start);
	}
	return (u8)(asset->tile_start + (u8)(frame * asset->frame_stride));
}

u8 JoustUzebox_MapSpriteTileBank(u8 sprite_id, u8 view_tile)
{
	const JoustUzeboxSpriteAsset *asset = JoustUzebox_FindSpriteAssetBySpriteId(sprite_id);

	(void)view_tile;
	if(asset == NULL){
		return JOUST_UZEBOX_ASSET_BANK_ACTORS;
	}
	return asset->tile_bank;
}

static u16 sprite_asset_last_tile(const JoustUzeboxSpriteAsset *asset)
{
	u16 frame_offset = 0u;
	u16 cells = (u16)(asset->cell_columns * asset->cell_rows);

	if(asset->view_tile_count != 0u){
		frame_offset = (u16)((u16)(asset->view_tile_count - 1u) * asset->frame_stride);
	}
	return (u16)((u16)asset->tile_start + frame_offset + cells - 1u);
}

static u8 ranges_overlap(const JoustUzeboxSpriteAsset *a, const JoustUzeboxSpriteAsset *b)
{
	u16 a0 = a->tile_start;
	u16 a1 = sprite_asset_last_tile(a);
	u16 b0 = b->tile_start;
	u16 b1 = sprite_asset_last_tile(b);

	return (a0 <= b1 && b0 <= a1) ? 1u : 0u;
}

u8 JoustUzebox_ValidateAssetManifest(void)
{
	u8 i;
	u8 j;

	for(i = 0u; i < JOUST_UZEBOX_TILE_ASSET_COUNT; i++){
		if(TileAssets[i].tile_bank >= JOUST_UZEBOX_ASSET_BANK_COUNT){
			return 0u;
		}
	}
	for(i = 0u; i < JOUST_UZEBOX_SPRITE_ASSET_COUNT; i++){
		const JoustUzeboxSpriteAsset *asset = &SpriteAssets[i];
		if(asset->view_tile_count == 0u || asset->frame_stride == 0u || asset->cell_columns == 0u || asset->cell_rows == 0u){
			return 0u;
		}
		if(asset->tile_bank >= JOUST_UZEBOX_ASSET_BANK_COUNT){
			return 0u;
		}
		if(sprite_asset_last_tile(asset) > 0xFFu){
			return 0u;
		}
		for(j = (u8)(i + 1u); j < JOUST_UZEBOX_SPRITE_ASSET_COUNT; j++){
			if(asset->tile_bank == SpriteAssets[j].tile_bank && ranges_overlap(asset, &SpriteAssets[j]) != 0u){
				return 0u;
			}
		}
	}
	return 1u;
}

#endif
