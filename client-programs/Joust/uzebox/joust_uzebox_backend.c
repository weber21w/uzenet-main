#include "joust_uzebox_backend.h"
#include "joust_uzebox_assets.h"

#include <string.h>

static u8 ceil_div8(u8 value)
{
	return (u8)((value + 7u) >> 3u);
}

u8 JoustUzebox_MapViewTile(u8 view_tile)
{
	if(view_tile>=JOUST_VIEW_TILE_LAVA_SURFACE_BASE && view_tile<=JOUST_VIEW_TILE_SHAKE_BASE+1u)return view_tile;
	const JoustUzeboxTileAsset *asset;

	if(view_tile >= JOUST_VIEW_TILE_GLYPH_BASE && view_tile < (u8)(JOUST_VIEW_TILE_GLYPH_BASE + JOUST_VIEW_TILE_GLYPH_COUNT)){
		return (u8)(JOUST_UZEBOX_TILE_GLYPH_BASE + (u8)(view_tile - JOUST_VIEW_TILE_GLYPH_BASE));
	}
	if(view_tile>=JOUST_VIEW_TILE_ROM_BASE && view_tile<JOUST_VIEW_TILE_GLYPH_BASE)return view_tile+JOUST_UZEBOX_TILE_ROM_BASE-JOUST_VIEW_TILE_ROM_BASE;
	asset = JoustUzebox_FindTileAsset(view_tile);
	return asset->tile_id;
}

u8 JoustUzebox_MapViewSpriteTile(u8 view_tile)
{
	const JoustUzeboxSpriteAsset *asset = JoustUzebox_FindSpriteAssetByViewTile(view_tile);
	u8 frame;

	if(asset == NULL){
		return JOUST_UZEBOX_INVALID_TILE;
	}
	frame = (u8)(view_tile - asset->view_tile_start);
	return (u8)(asset->tile_start + (u8)(frame * asset->frame_stride));
}

void JoustUzebox_ClearFrame(JoustUzeboxFrame *frame)
{
	if(frame == NULL){
		return;
	}
	memset(frame, 0, sizeof(*frame));
}

static void copy_tiles(const JoustViewFrame *view, JoustUzeboxFrame *out)
{
	u8 row;
	u8 col;

	for(row = 0u; row < JOUST_UZEBOX_TILE_ROWS; row++){
		for(col = 0u; col < JOUST_UZEBOX_TILE_COLUMNS; col++){
			out->vram[row][col] = JoustUzebox_MapViewTile(view->tiles[row][col]);
		}
	}
}

static u8 map_flags(u8 view_flags, u8 secondary)
{
	u8 flags = 0u;

	if((view_flags & JoustViewSpriteFlag_FlipX) != 0u){
		flags |= JOUST_UZEBOX_FLAG_FLIP_X;
	}
	if((view_flags & JoustViewSpriteFlag_Invulnerable) != 0u){
		flags |= JOUST_UZEBOX_FLAG_INVULNERABLE;
	}
	if((view_flags & JoustViewSpriteFlag_Airborne) != 0u){
		flags |= JOUST_UZEBOX_FLAG_AIRBORNE;
	}
	if((view_flags & JoustViewSpriteFlag_Hit) != 0u){
		flags |= JOUST_UZEBOX_FLAG_HIT;
	}
	if((view_flags & JoustViewSpriteFlag_Born) != 0u){
		flags |= JOUST_UZEBOX_FLAG_BORN;
	}
	if((view_flags & JoustViewSpriteFlag_TrollHeld) != 0u){
		flags |= JOUST_UZEBOX_FLAG_TROLL_HELD;
	}
	if(secondary != 0u){
		flags |= JOUST_UZEBOX_FLAG_SECONDARY_CELL;
	}
	return flags;
}

static void add_uzebox_sprite(JoustUzeboxFrame *out, u8 x, u8 y, u8 tile, u8 tile_bank, u8 flags, u8 priority, u8 source_sprite_id, u8 source_object_index)
{
	JoustUzeboxSprite *sprite;

	if(out->sprite_count >= JOUST_UZEBOX_MAX_SPRITES){
		out->overflow_count++;
		return;
	}
	sprite = &out->sprites[out->sprite_count++];
	sprite->x = x;
	sprite->y = y;
	sprite->tile = tile;
	sprite->tile_bank = tile_bank;
	sprite->flags = flags;
	sprite->priority = priority;
	sprite->source_sprite_id = source_sprite_id;
	sprite->source_object_index = source_object_index;
	if(priority > out->highest_priority){
		out->highest_priority = priority;
	}
}

static void emit_sprite_cells(const JoustViewSprite *view_sprite, JoustUzeboxFrame *out)
{
	u8 cols = ceil_div8(view_sprite->w);
	u8 rows = ceil_div8(view_sprite->h);
	u8 base_tile = JoustUzebox_MapSpriteTile(view_sprite->sprite_id, view_sprite->tile_id);
	u8 tile_bank = JoustUzebox_MapSpriteTileBank(view_sprite->sprite_id, view_sprite->tile_id);
	u8 row;
	u8 col;

	if(cols == 0u){
		cols = 1u;
	}
	if(rows == 0u){
		rows = 1u;
	}
	for(row = 0u; row < rows; row++){
		for(col = 0u; col < cols; col++){
			u8 cell_index = (u8)((row * cols) + col);
			u8 draw_col = col;
			if((view_sprite->flags & JoustViewSpriteFlag_FlipX) != 0u){
				draw_col = tile_bank == JOUST_UZEBOX_ASSET_BANK_ACTORS
					? (u8)(0u - col) : (u8)((cols - 1u) - col);
			}
			add_uzebox_sprite(out,
				(u8)(view_sprite->x + (draw_col << 3u)),
				(u8)(view_sprite->y + (row << 3u)),
				(u8)(base_tile + cell_index),
				tile_bank,
				map_flags(view_sprite->flags, cell_index),
				view_sprite->priority,
				view_sprite->sprite_id,
				view_sprite->object_index);
		}
	}
}

static void emit_sprites(const JoustViewFrame *view, JoustUzeboxFrame *out)
{
	u8 priority;
	u8 index;

	for(priority = JoustViewPriority_Background; priority <= JoustViewPriority_Hud; priority++){
		for(index = 0u; index < view->sprite_count; index++){
			if(view->sprites[index].priority == priority){
				emit_sprite_cells(&view->sprites[index], out);
			}
		}
	}
}

void JoustUzebox_BuildFrameFromView(const JoustViewFrame *view, JoustUzeboxFrame *out)
{
	if(view == NULL || out == NULL){
		return;
	}
	JoustUzebox_ClearFrame(out);
	out->view_sprite_count = view->sprite_count;
	out->view_overflow_count = view->summary.overflow_sprites;
	copy_tiles(view, out);
	emit_sprites(view, out);
}

void JoustUzebox_BuildFrame(JoustUzeboxFrame *out)
{
	JoustViewFrame view;

	if(out == NULL){
		return;
	}
	JoustView_BuildMode3LikeFrame(&view);
	JoustUzebox_BuildFrameFromView(&view, out);
}
