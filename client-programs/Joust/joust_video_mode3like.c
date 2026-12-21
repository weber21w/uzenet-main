#include "joust_video_mode3like.h"
#include "joust_uzebox_assets.h"

#if defined(__AVR__)
#include <avr/pgmspace.h>
#ifndef JOUST_UZEBOX_ASSET_PROGMEM
#define JOUST_UZEBOX_ASSET_PROGMEM PROGMEM
#endif
#define JOUST_VM3LIKE_READ_ASSET_BYTE(ptr) pgm_read_byte(ptr)
#else
#define JOUST_VM3LIKE_READ_ASSET_BYTE(ptr) (*(const unsigned char *)(ptr))
#endif

#include "joust_uzebox_asset_banks.h"

#include <string.h>

static JoustUzeboxFrame s_backend_frame;
static u8 s_tile_vram[JOUST_VM3LIKE_TILE_COUNT];
static u8 s_dirty_tiles[JOUST_VM3LIKE_TILE_COUNT];
static JoustVideoMode3LikeDirtyRegion s_dirty_region;
static JoustVideoMode3LikeVramUpdateCommand s_vram_update_commands[JOUST_VM3LIKE_MAX_VRAM_UPDATE_COMMANDS];
static u16 s_vram_update_count;
static u16 s_vram_update_overflow_count;
static u8 s_force_full_dirty;
static JoustUzeboxSprite s_sprites[JOUST_VM3LIKE_MAX_SPRITES];
static JoustVideoMode3LikeScanlineSprites s_scanline_sprites[JOUST_VM3LIKE_SCANLINE_COUNT];
static JoustVideoMode3LikeScanlineSpriteRow s_scanline_sprite_rows[JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE];
static u8 s_scanline_sprite_row_count;
static JoustVideoMode3LikeScanlineSpriteSpan s_scanline_sprite_spans[JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE];
static u8 s_scanline_sprite_span_count;
#if JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM
static JoustVideoMode3LikeScanlineSpriteSpan s_frame_sprite_spans[JOUST_VM3LIKE_MAX_FRAME_SPRITE_SPANS];
static JoustVideoMode3LikeScanlineSpanRange s_scanline_sprite_span_ranges[JOUST_VM3LIKE_SCANLINE_COUNT];
static u8 s_frame_sprite_span_byte_stream[JOUST_VM3LIKE_FRAME_COMPACT_SPAN_STREAM_CAPACITY];
static JoustVideoMode3LikeScanlineCompactSpanRange s_scanline_sprite_span_byte_ranges[JOUST_VM3LIKE_SCANLINE_COUNT];
static JoustVideoMode3LikeScanlineCompactByteRange s_scanline_sprite_compact_byte_ranges[JOUST_VM3LIKE_SCANLINE_COUNT];
#endif
static u16 s_frame_sprite_span_count;
static u16 s_frame_sprite_span_overflow_count;
static u16 s_frame_sprite_span_byte_stream_used;
static u16 s_frame_sprite_span_byte_stream_overflow_count;
static u8 s_scanline_pixels[JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT];
static u8 s_scanline_packed[JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT];
static JoustVideoMode3LikeScanlineCost s_scanline_cost[JOUST_VM3LIKE_SCANLINE_COUNT];
static JoustVideoMode3LikeCostEstimate s_cost_estimate;
static JoustVideoMode3LikeStats s_stats;

static u8 scanline_sprite_span_has_mask(const JoustVideoMode3LikeScanlineSpriteSpan *span);
static u8 compact_sprite_span_encoded_size(const JoustVideoMode3LikeScanlineSpriteSpan *span);

static void sync_dirty_stats(void)
{
	s_stats.dirty_tile_count = s_dirty_region.count;
	s_stats.dirty_min_col = s_dirty_region.min_col;
	s_stats.dirty_min_row = s_dirty_region.min_row;
	s_stats.dirty_max_col = s_dirty_region.max_col;
	s_stats.dirty_max_row = s_dirty_region.max_row;
	s_stats.vram_update_count = s_vram_update_count;
	s_stats.vram_update_overflow_count = s_vram_update_overflow_count;
}

static void sync_cost_stats(void)
{
	s_stats.estimated_pixel_ops = s_cost_estimate.estimated_pixel_ops;
	s_stats.estimated_sprite_pixel_tests = s_cost_estimate.sprite_pixel_tests;
	s_stats.sprite_span_count = s_cost_estimate.sprite_span_count;
	s_stats.sprite_span_patch_bytes = s_cost_estimate.sprite_span_patch_bytes;
	s_stats.sprite_span_command_bytes = s_cost_estimate.sprite_span_command_bytes;
	s_stats.sprite_span_compact_bytes = s_cost_estimate.sprite_span_compact_bytes;
	s_stats.frame_sprite_span_count = s_cost_estimate.frame_sprite_span_count;
	s_stats.frame_sprite_span_overflow_count = s_cost_estimate.frame_sprite_span_overflow_count;
	s_stats.frame_sprite_span_byte_stream_used = s_cost_estimate.frame_sprite_span_byte_stream_used;
	s_stats.frame_sprite_span_byte_stream_overflow_count = s_cost_estimate.frame_sprite_span_byte_stream_overflow_count;
	s_stats.frame_sprite_span_command_bytes = s_cost_estimate.frame_sprite_span_command_bytes;
	s_stats.frame_sprite_span_compact_bytes = s_cost_estimate.frame_sprite_span_compact_bytes;
	s_stats.scanline_span_range_bytes = s_cost_estimate.scanline_span_range_bytes;
	s_stats.scanline_compact_span_range_bytes = s_cost_estimate.scanline_compact_span_range_bytes;
	s_stats.scanline_compact_byte_range_bytes = s_cost_estimate.scanline_compact_byte_range_bytes;
	s_stats.frame_span_stream_bytes = s_cost_estimate.frame_span_stream_bytes;
	s_stats.frame_compact_span_stream_bytes = s_cost_estimate.frame_compact_span_stream_bytes;
	s_stats.frame_compact_render_stream_bytes = s_cost_estimate.frame_compact_render_stream_bytes;
	s_stats.packed_frame_bytes = s_cost_estimate.packed_frame_bytes;
	s_stats.packed_scanline_bytes = s_cost_estimate.packed_scanline_bytes;
	s_stats.max_scanline_pixel_ops = s_cost_estimate.max_scanline_pixel_ops;
	s_stats.max_scanline_sprite_pixel_tests = s_cost_estimate.max_scanline_sprite_pixel_tests;
	s_stats.max_scanline_sprite_span_command_bytes = s_cost_estimate.max_scanline_sprite_span_command_bytes;
	s_stats.max_scanline_sprite_span_compact_bytes = s_cost_estimate.max_scanline_sprite_span_compact_bytes;
	s_stats.max_scanline_sprite_span_count = s_cost_estimate.max_scanline_sprite_span_count;
	s_stats.max_scanline_sprite_span_patch_bytes = s_cost_estimate.max_scanline_sprite_span_patch_bytes;
	s_stats.costliest_scanline = s_cost_estimate.costliest_scanline;
	s_stats.busiest_span_scanline = s_cost_estimate.busiest_span_scanline;
	s_stats.busiest_compact_span_scanline = s_cost_estimate.busiest_compact_span_scanline;
}

static void reset_dirty_region(void)
{
	s_dirty_region.count = 0u;
	s_dirty_region.min_col = 0u;
	s_dirty_region.min_row = 0u;
	s_dirty_region.max_col = 0u;
	s_dirty_region.max_row = 0u;
}

static void clear_vram_update_commands(void)
{
	s_vram_update_count = 0u;
	s_vram_update_overflow_count = 0u;
}

static void clear_frame_sprite_span_commands(void)
{
#if JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM
	memset(s_frame_sprite_spans, 0, sizeof(s_frame_sprite_spans));
	memset(s_scanline_sprite_span_ranges, 0, sizeof(s_scanline_sprite_span_ranges));
	memset(s_frame_sprite_span_byte_stream, 0, sizeof(s_frame_sprite_span_byte_stream));
	memset(s_scanline_sprite_span_byte_ranges, 0, sizeof(s_scanline_sprite_span_byte_ranges));
	memset(s_scanline_sprite_compact_byte_ranges, 0, sizeof(s_scanline_sprite_compact_byte_ranges));
#endif
	s_frame_sprite_span_count = 0u;
	s_frame_sprite_span_overflow_count = 0u;
	s_frame_sprite_span_byte_stream_used = 0u;
	s_frame_sprite_span_byte_stream_overflow_count = 0u;
}

static void append_vram_update_command(u16 tile_index)
{
	if(tile_index >= JOUST_VM3LIKE_TILE_COUNT){
		return;
	}
	if(s_vram_update_count >= JOUST_VM3LIKE_MAX_VRAM_UPDATE_COMMANDS){
		s_vram_update_overflow_count = (u16)(s_vram_update_overflow_count + 1u);
		return;
	}
	s_vram_update_commands[s_vram_update_count].tile_index = tile_index;
	s_vram_update_commands[s_vram_update_count].tile_id = s_tile_vram[tile_index];
	s_vram_update_count = (u16)(s_vram_update_count + 1u);
}

void JoustVideoMode3Like_ClearDirtyTiles(void)
{
	memset(s_dirty_tiles, 0, sizeof(s_dirty_tiles));
	reset_dirty_region();
	clear_vram_update_commands();
	sync_dirty_stats();
}

void JoustVideoMode3Like_MarkTileDirty(u8 col, u8 row)
{
	u16 index;

	if(col >= JOUST_VM3LIKE_TILE_COLUMNS || row >= JOUST_VM3LIKE_TILE_ROWS){
		return;
	}
	index = (u16)(((u16)row * JOUST_VM3LIKE_TILE_COLUMNS) + col);
	if(s_dirty_tiles[index] != 0u){
		return;
	}
	s_dirty_tiles[index] = 1u;
	if(s_dirty_region.count == 0u){
		s_dirty_region.min_col = col;
		s_dirty_region.max_col = col;
		s_dirty_region.min_row = row;
		s_dirty_region.max_row = row;
	}else{
		if(col < s_dirty_region.min_col){ s_dirty_region.min_col = col; }
		if(col > s_dirty_region.max_col){ s_dirty_region.max_col = col; }
		if(row < s_dirty_region.min_row){ s_dirty_region.min_row = row; }
		if(row > s_dirty_region.max_row){ s_dirty_region.max_row = row; }
	}
	s_dirty_region.count = (u16)(s_dirty_region.count + 1u);
	append_vram_update_command(index);
	sync_dirty_stats();
}

void JoustVideoMode3Like_MarkAllTilesDirty(void)
{
	u8 row;
	u8 col;

	JoustVideoMode3Like_ClearDirtyTiles();
	for(row = 0u; row < JOUST_VM3LIKE_TILE_ROWS; row++){
		for(col = 0u; col < JOUST_VM3LIKE_TILE_COLUMNS; col++){
			JoustVideoMode3Like_MarkTileDirty(col, row);
		}
	}
}

static void linearize_tilemap(void)
{
	u8 row;
	u8 col;
	u16 dst = 0u;

	JoustVideoMode3Like_ClearDirtyTiles();
	for(row = 0u; row < JOUST_VM3LIKE_TILE_ROWS; row++){
		for(col = 0u; col < JOUST_VM3LIKE_TILE_COLUMNS; col++){
			u8 new_tile = s_backend_frame.vram[row][col];
			if(s_force_full_dirty != 0u || s_tile_vram[dst] != new_tile){
				s_tile_vram[dst] = new_tile;
				JoustVideoMode3Like_MarkTileDirty(col, row);
			}else{
				s_tile_vram[dst] = new_tile;
			}
			dst = (u16)(dst + 1u);
		}
	}
	s_force_full_dirty = 0u;
}

static void copy_sprite_cells(void)
{
	u8 count = s_backend_frame.sprite_count;

	if(count > JOUST_VM3LIKE_MAX_SPRITES){
		count = JOUST_VM3LIKE_MAX_SPRITES;
	}
	if(count != 0u){
		memcpy(s_sprites, s_backend_frame.sprites, (size_t)count * sizeof(s_sprites[0]));
	}
	if(count < JOUST_VM3LIKE_MAX_SPRITES){
		memset(&s_sprites[count], 0, (size_t)(JOUST_VM3LIKE_MAX_SPRITES - count) * sizeof(s_sprites[0]));
	}
}


static s8 compare_sprite_draw_order(u8 a_index, u8 b_index)
{
	const JoustUzeboxSprite *a = &s_sprites[a_index];
	const JoustUzeboxSprite *b = &s_sprites[b_index];

	if(a->priority < b->priority){ return -1; }
	if(a->priority > b->priority){ return 1; }
	if(a->y < b->y){ return -1; }
	if(a->y > b->y){ return 1; }
	if(a->x < b->x){ return -1; }
	if(a->x > b->x){ return 1; }
	if(a_index < b_index){ return -1; }
	if(a_index > b_index){ return 1; }
	return 0;
}

static void sort_scanline_list(JoustVideoMode3LikeScanlineSprites *line)
{
	u8 i;

	for(i = 1u; i < line->count; i++){
		u8 value = line->sprite_index[i];
		u8 j = i;
		while(j != 0u && compare_sprite_draw_order(value, line->sprite_index[(u8)(j - 1u)]) < 0){
			line->sprite_index[j] = line->sprite_index[(u8)(j - 1u)];
			j = (u8)(j - 1u);
		}
		line->sprite_index[j] = value;
	}
}

static void insert_scanline_sprite(JoustVideoMode3LikeScanlineSprites *line, u8 sprite_index)
{
	u8 pos;

	if(line->count < JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE){
		pos = line->count;
		line->count = (u8)(line->count + 1u);
		while(pos != 0u && compare_sprite_draw_order(sprite_index, line->sprite_index[(u8)(pos - 1u)]) < 0){
			line->sprite_index[pos] = line->sprite_index[(u8)(pos - 1u)];
			pos = (u8)(pos - 1u);
		}
		line->sprite_index[pos] = sprite_index;
		return;
	}

	line->overflow_count = (u8)(line->overflow_count + 1u);
	if(compare_sprite_draw_order(sprite_index, line->sprite_index[0]) <= 0){
		return;
	}
	line->sprite_index[0] = sprite_index;
	sort_scanline_list(line);
}

void JoustVideoMode3Like_RebuildScanlineLists(void)
{
	u8 i;

	memset(s_scanline_sprites, 0, sizeof(s_scanline_sprites));
	for(i = 0u; i < s_stats.sprite_count && i < JOUST_VM3LIKE_MAX_SPRITES; i++){
		u8 y = s_sprites[i].y;
		u8 end;
		u8 scanline;

		if(y >= JOUST_VM3LIKE_SCANLINE_COUNT){
			continue;
		}
		end = (u8)(y + JOUST_VM3LIKE_PIXELS_PER_TILE);
		if(end < y || end > JOUST_VM3LIKE_SCANLINE_COUNT){
			end = JOUST_VM3LIKE_SCANLINE_COUNT;
		}
		for(scanline = y; scanline < end; scanline++){
			insert_scanline_sprite(&s_scanline_sprites[scanline], i);
		}
	}
}

static void update_scanline_stats(void)
{
	u8 scanline;
	u8 busiest = 0u;
	u8 busiest_count = 0u;
	u8 overflow = 0u;

	for(scanline = 0u; scanline < JOUST_VM3LIKE_SCANLINE_COUNT; scanline++){
		if(s_scanline_sprites[scanline].count > busiest_count){
			busiest_count = s_scanline_sprites[scanline].count;
			busiest = scanline;
		}
		overflow = (u8)(overflow + s_scanline_sprites[scanline].overflow_count);
	}
	s_stats.max_scanline_sprites = JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE;
	s_stats.busiest_scanline = busiest;
	s_stats.busiest_scanline_sprite_count = busiest_count;
	s_stats.scanline_overflow_count = overflow;
}

static void update_stats(void)
{
	s_stats.tile_columns = JOUST_VM3LIKE_TILE_COLUMNS;
	s_stats.tile_rows = JOUST_VM3LIKE_TILE_ROWS;
	s_stats.sprite_count = s_backend_frame.sprite_count;
	s_stats.sprite_overflow_count = s_backend_frame.overflow_count;
	s_stats.source_view_sprite_count = s_backend_frame.view_sprite_count;
	s_stats.source_view_overflow_count = s_backend_frame.view_overflow_count;
	s_stats.highest_priority = s_backend_frame.highest_priority;
	s_stats.generated_bank_count = JOUST_UZEBOX_GENERATED_BANK_COUNT;
	update_scanline_stats();
	s_stats.dirty_tile_count = s_dirty_region.count;
	s_stats.dirty_min_col = s_dirty_region.min_col;
	s_stats.dirty_min_row = s_dirty_region.min_row;
	s_stats.dirty_max_col = s_dirty_region.max_col;
	s_stats.dirty_max_row = s_dirty_region.max_row;
	s_stats.vram_update_count = s_vram_update_count;
	s_stats.vram_update_overflow_count = s_vram_update_overflow_count;
	sync_cost_stats();
}

static const unsigned char *generated_bank_data(u8 tile_bank)
{
	switch(tile_bank){
	case JOUST_UZEBOX_ASSET_BANK_BG:
		return JoustUzeboxTileBankBg;
	case JOUST_UZEBOX_ASSET_BANK_ACTORS:
		return JoustUzeboxTileBankActors;
	case JOUST_UZEBOX_ASSET_BANK_RIDERS_EGGS:
		return JoustUzeboxTileBankRidersEggs;
	case JOUST_UZEBOX_ASSET_BANK_LARGE_EFFECTS:
		return JoustUzeboxTileBankLargeEffects;
	case JOUST_UZEBOX_ASSET_BANK_HUD:
		return JoustUzeboxTileBankHud;
	default:
		return 0;
	}
}

u16 JoustVideoMode3Like_GetGeneratedTileCount(u8 tile_bank)
{
	switch(tile_bank){
	case JOUST_UZEBOX_ASSET_BANK_BG:
		return JOUST_UZEBOX_GENERATED_BANK_BG_TILE_COUNT;
	case JOUST_UZEBOX_ASSET_BANK_ACTORS:
		return JOUST_UZEBOX_GENERATED_BANK_ACTORS_TILE_COUNT;
	case JOUST_UZEBOX_ASSET_BANK_RIDERS_EGGS:
		return JOUST_UZEBOX_GENERATED_BANK_RIDERS_EGGS_TILE_COUNT;
	case JOUST_UZEBOX_ASSET_BANK_LARGE_EFFECTS:
		return JOUST_UZEBOX_GENERATED_BANK_LARGE_EFFECTS_TILE_COUNT;
	case JOUST_UZEBOX_ASSET_BANK_HUD:
		return JOUST_UZEBOX_GENERATED_BANK_HUD_TILE_COUNT;
	default:
		return 0u;
	}
}

u8 JoustVideoMode3Like_ReadTilePackedByte(u8 tile_bank, u8 tile, u8 row, u8 byte_col)
{
	const unsigned char *bank = generated_bank_data(tile_bank);
	u16 tile_count = JoustVideoMode3Like_GetGeneratedTileCount(tile_bank);
	u16 offset;

	if(bank == 0 || tile >= tile_count || row >= JOUST_VM3LIKE_PIXELS_PER_TILE || byte_col >= 4u){
		return 0u;
	}
	offset = (u16)(((u16)tile * JOUST_VM3LIKE_BYTES_PER_TILE) + ((u16)row << 2u) + byte_col);
	return JOUST_VM3LIKE_READ_ASSET_BYTE(&bank[offset]);
}

u8 JoustVideoMode3Like_ReadTilePixel(u8 tile_bank, u8 tile, u8 x, u8 y)
{
	u8 packed;

	if(x >= JOUST_VM3LIKE_PIXELS_PER_TILE || y >= JOUST_VM3LIKE_PIXELS_PER_TILE){
		return 0u;
	}
	packed = JoustVideoMode3Like_ReadTilePackedByte(tile_bank, tile, y, (u8)(x >> 1u));
	if(tile_bank == JOUST_UZEBOX_ASSET_BANK_BG){
		packed = JOUST_VM3LIKE_READ_ASSET_BYTE(&JoustUzeboxMode13ExtendedToStandard[packed]);
	}
	if((x & 1u) == 0u){
		packed = (u8)(packed & 0x0Fu);
	}else{
		packed = (u8)(packed >> 4u);
	}
	if(tile_bank != JOUST_UZEBOX_ASSET_BANK_BG && packed == JOUST_UZEBOX_GENERATED_MODE13_SPRITE_TRANSPARENT){
		return 0u;
	}
	return packed;
}

u8 JoustVideoMode3Like_ReadSpritePixel(const JoustUzeboxSprite *sprite, u8 x, u8 y)
{
	if(sprite == 0 || x >= JOUST_VM3LIKE_PIXELS_PER_TILE || y >= JOUST_VM3LIKE_PIXELS_PER_TILE){
		return 0u;
	}
	if((sprite->flags & JOUST_UZEBOX_FLAG_FLIP_X) != 0u){
		x = (u8)(7u - x);
	}
	return JoustVideoMode3Like_ReadTilePixel(sprite->tile_bank, sprite->tile, x, y);
}

static void estimate_scanline_sprite_span_cost(u8 scanline, JoustVideoMode3LikeScanlineCost *line_cost)
{
	JoustVideoMode3LikeScanlineSpriteRow rows[JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE];
	u8 row_count;
	u8 i;

	if(line_cost == 0){
		return;
	}
	row_count = JoustVideoMode3Like_BuildScanlineSpriteRows(scanline, rows, JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE);
	for(i = 0u; i < row_count; i++){
		JoustVideoMode3LikeScanlineSpriteSpan span;

		if(JoustVideoMode3Like_BuildScanlineSpriteSpan(&rows[i], &span) == 0u){
			continue;
		}
		if(scanline_sprite_span_has_mask(&span) == 0u){
			continue;
		}
		line_cost->sprite_span_count = (u8)(line_cost->sprite_span_count + 1u);
		line_cost->sprite_span_patch_bytes = (u8)(line_cost->sprite_span_patch_bytes + span.byte_count);
		line_cost->sprite_span_compact_bytes = (u16)(line_cost->sprite_span_compact_bytes + compact_sprite_span_encoded_size(&span));
	}
	line_cost->sprite_span_command_bytes = (u16)((u16)line_cost->sprite_span_count * JOUST_VM3LIKE_SPRITE_SPAN_COMMAND_BYTES);
}

void JoustVideoMode3Like_RebuildCostEstimate(void)
{
	u16 scanline;

	memset(s_scanline_cost, 0, sizeof(s_scanline_cost));
	memset(&s_cost_estimate, 0, sizeof(s_cost_estimate));
	s_cost_estimate.background_pixels = (u32)JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT * (u32)JOUST_VM3LIKE_SCANLINE_COUNT;
	s_cost_estimate.packed_scanline_bytes = JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT;
	s_cost_estimate.packed_frame_bytes = (u32)JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT * (u32)JOUST_VM3LIKE_SCANLINE_COUNT;
	s_cost_estimate.dirty_tile_count = s_dirty_region.count;
	s_cost_estimate.vram_update_count = s_vram_update_count;
	s_cost_estimate.vram_update_overflow_count = s_vram_update_overflow_count;
	s_cost_estimate.frame_sprite_span_count = s_frame_sprite_span_count;
	s_cost_estimate.frame_sprite_span_overflow_count = s_frame_sprite_span_overflow_count;
	s_cost_estimate.frame_sprite_span_byte_stream_used = s_frame_sprite_span_byte_stream_used;
	s_cost_estimate.frame_sprite_span_byte_stream_overflow_count = s_frame_sprite_span_byte_stream_overflow_count;
	s_cost_estimate.frame_sprite_span_command_bytes = (u32)s_frame_sprite_span_count * (u32)JOUST_VM3LIKE_SPRITE_SPAN_COMMAND_BYTES;
	s_cost_estimate.frame_sprite_span_compact_bytes = s_frame_sprite_span_byte_stream_used;
	s_cost_estimate.scanline_span_range_bytes = (u16)((u16)JOUST_VM3LIKE_SCANLINE_COUNT * JOUST_VM3LIKE_SCANLINE_SPAN_RANGE_BYTES);
	s_cost_estimate.scanline_compact_span_range_bytes = (u16)((u16)JOUST_VM3LIKE_SCANLINE_COUNT * JOUST_VM3LIKE_SCANLINE_COMPACT_SPAN_RANGE_BYTES);
	s_cost_estimate.scanline_compact_byte_range_bytes = (u16)((u16)JOUST_VM3LIKE_SCANLINE_COUNT * JOUST_VM3LIKE_SCANLINE_COMPACT_BYTE_RANGE_BYTES);
	s_cost_estimate.frame_span_stream_bytes = s_cost_estimate.frame_sprite_span_command_bytes + s_cost_estimate.scanline_span_range_bytes;
	s_cost_estimate.frame_compact_span_stream_bytes = s_cost_estimate.frame_sprite_span_compact_bytes + s_cost_estimate.scanline_compact_span_range_bytes;
	s_cost_estimate.frame_compact_render_stream_bytes = s_cost_estimate.frame_sprite_span_compact_bytes + s_cost_estimate.scanline_compact_byte_range_bytes;
	s_cost_estimate.sprite_cell_count = s_stats.sprite_count;
	s_cost_estimate.sprite_overflow_count = s_stats.sprite_overflow_count;
	s_cost_estimate.busiest_scanline = s_stats.busiest_scanline;
	s_cost_estimate.busiest_scanline_sprite_count = s_stats.busiest_scanline_sprite_count;
	s_cost_estimate.scanline_overflow_count = s_stats.scanline_overflow_count;
	s_cost_estimate.has_sprite_overflow = s_stats.sprite_overflow_count != 0u ? 1u : 0u;
	s_cost_estimate.has_scanline_overflow = s_stats.scanline_overflow_count != 0u ? 1u : 0u;
	s_cost_estimate.has_vram_update_overflow = s_vram_update_overflow_count != 0u ? 1u : 0u;
	s_cost_estimate.has_frame_sprite_span_overflow = s_frame_sprite_span_overflow_count != 0u ? 1u : 0u;
	s_cost_estimate.has_frame_sprite_span_byte_stream_overflow = s_frame_sprite_span_byte_stream_overflow_count != 0u ? 1u : 0u;

	for(scanline = 0u; scanline < JOUST_VM3LIKE_SCANLINE_COUNT; scanline++){
		const JoustVideoMode3LikeScanlineSprites *line = &s_scanline_sprites[scanline];
		JoustVideoMode3LikeScanlineCost *line_cost = &s_scanline_cost[scanline];
		u8 i;

		line_cost->background_pixels = JOUST_VM3LIKE_BACKGROUND_PIXELS_PER_SCANLINE;
		line_cost->sprite_scanline_refs = line->count;
		line_cost->sprite_overflow_count = line->overflow_count;
		s_cost_estimate.sprite_scanline_refs += line->count;
		for(i = 0u; i < line->count; i++){
			u8 sprite_index = line->sprite_index[i];
			const JoustUzeboxSprite *sprite;
			u8 local_y;
			u8 local_x;

			if(sprite_index >= s_stats.sprite_count || sprite_index >= JOUST_VM3LIKE_MAX_SPRITES){
				continue;
			}
			sprite = &s_sprites[sprite_index];
			if(scanline < sprite->y){
				continue;
			}
			local_y = (u8)(scanline - sprite->y);
			if(local_y >= JOUST_VM3LIKE_PIXELS_PER_TILE){
				continue;
			}
			for(local_x = 0u; local_x < JOUST_VM3LIKE_PIXELS_PER_TILE; local_x++){
				u16 screen_x = (u16)sprite->x + local_x;
				u8 color;

				if(screen_x >= JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT){
					continue;
				}
				line_cost->sprite_pixel_tests = (u16)(line_cost->sprite_pixel_tests + 1u);
				color = JoustVideoMode3Like_ReadSpritePixel(sprite, local_x, local_y);
				if(color != 0u){
					line_cost->sprite_opaque_pixels = (u16)(line_cost->sprite_opaque_pixels + 1u);
				}
			}
		}
		estimate_scanline_sprite_span_cost((u8)scanline, line_cost);
		line_cost->estimated_pixel_ops = (u16)(line_cost->background_pixels + line_cost->sprite_pixel_tests);
		s_cost_estimate.sprite_pixel_tests += line_cost->sprite_pixel_tests;
		s_cost_estimate.sprite_opaque_pixels += line_cost->sprite_opaque_pixels;
		s_cost_estimate.sprite_span_count += line_cost->sprite_span_count;
		s_cost_estimate.sprite_span_patch_bytes += line_cost->sprite_span_patch_bytes;
		s_cost_estimate.sprite_span_command_bytes += line_cost->sprite_span_command_bytes;
		s_cost_estimate.sprite_span_compact_bytes += line_cost->sprite_span_compact_bytes;
		if(line_cost->sprite_span_count > s_cost_estimate.max_scanline_sprite_span_count ||
			(line_cost->sprite_span_count == s_cost_estimate.max_scanline_sprite_span_count && line_cost->sprite_span_patch_bytes > s_cost_estimate.max_scanline_sprite_span_patch_bytes)){
			s_cost_estimate.max_scanline_sprite_span_count = line_cost->sprite_span_count;
			s_cost_estimate.max_scanline_sprite_span_patch_bytes = line_cost->sprite_span_patch_bytes;
			s_cost_estimate.max_scanline_sprite_span_command_bytes = line_cost->sprite_span_command_bytes;
			s_cost_estimate.max_scanline_sprite_span_compact_bytes = line_cost->sprite_span_compact_bytes;
			s_cost_estimate.busiest_span_scanline = (u8)scanline;
		}
		if(line_cost->sprite_span_compact_bytes > s_cost_estimate.max_scanline_sprite_span_compact_bytes){
			s_cost_estimate.max_scanline_sprite_span_compact_bytes = line_cost->sprite_span_compact_bytes;
			s_cost_estimate.busiest_compact_span_scanline = (u8)scanline;
		}
		if(line_cost->estimated_pixel_ops > s_cost_estimate.max_scanline_pixel_ops){
			s_cost_estimate.max_scanline_pixel_ops = line_cost->estimated_pixel_ops;
			s_cost_estimate.max_scanline_sprite_pixel_tests = line_cost->sprite_pixel_tests;
			s_cost_estimate.costliest_scanline = (u8)scanline;
		}
	}
	s_cost_estimate.estimated_pixel_ops = s_cost_estimate.background_pixels + s_cost_estimate.sprite_pixel_tests;
	sync_cost_stats();
}

const JoustVideoMode3LikeCostEstimate *JoustVideoMode3Like_GetCostEstimate(void)
{
	return &s_cost_estimate;
}

const JoustVideoMode3LikeScanlineCost *JoustVideoMode3Like_GetScanlineCost(u8 scanline)
{
	if(scanline >= JOUST_VM3LIKE_SCANLINE_COUNT){
		return 0;
	}
	return &s_scanline_cost[scanline];
}


u8 JoustVideoMode3Like_ReadBackgroundPixel(u8 x, u8 y)
{
	u8 tile_col;
	u8 tile_row;
	u8 tile;

	if(x >= JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT || y >= JOUST_VM3LIKE_SCANLINE_COUNT){
		return 0u;
	}
	tile_col = (u8)(x >> 3u);
	tile_row = (u8)(y >> 3u);
	tile = s_tile_vram[((u16)tile_row * JOUST_VM3LIKE_TILE_COLUMNS) + tile_col];
	return JoustVideoMode3Like_ReadTilePixel(JOUST_UZEBOX_ASSET_BANK_BG, tile, (u8)(x & 7u), (u8)(y & 7u));
}

static u8 build_scanline_sprite_row_from_index(u8 scanline, u8 sprite_index, JoustVideoMode3LikeScanlineSpriteRow *out_row)
{
	const JoustUzeboxSprite *sprite;
	u16 max_x;

	if(out_row == 0 || sprite_index >= s_stats.sprite_count || sprite_index >= JOUST_VM3LIKE_MAX_SPRITES){
		return 0u;
	}
	sprite = &s_sprites[sprite_index];
	if(scanline < sprite->y){
		return 0u;
	}
	out_row->local_y = (u8)(scanline - sprite->y);
	if(out_row->local_y >= JOUST_VM3LIKE_PIXELS_PER_TILE || sprite->x >= JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT){
		return 0u;
	}
	out_row->sprite_index = sprite_index;
	out_row->screen_x = sprite->x;
	out_row->local_x = 0u;
	max_x = (u16)sprite->x + JOUST_VM3LIKE_PIXELS_PER_TILE;
	if(max_x > JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT){
		out_row->pixel_count = (u8)(JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT - sprite->x);
	}else{
		out_row->pixel_count = JOUST_VM3LIKE_PIXELS_PER_TILE;
	}
	out_row->tile = sprite->tile;
	out_row->tile_bank = sprite->tile_bank;
	out_row->flags = sprite->flags;
	return out_row->pixel_count != 0u ? 1u : 0u;
}

u8 JoustVideoMode3Like_BuildScanlineSpriteRows(u8 scanline, JoustVideoMode3LikeScanlineSpriteRow *out_rows, u8 max_rows)
{
	const JoustVideoMode3LikeScanlineSprites *line;
	u8 i;
	u8 count = 0u;

	if(out_rows == 0 || max_rows == 0u || scanline >= JOUST_VM3LIKE_SCANLINE_COUNT){
		return 0u;
	}
	line = &s_scanline_sprites[scanline];
	for(i = 0u; i < line->count && count < max_rows; i++){
		JoustVideoMode3LikeScanlineSpriteRow row;
		if(build_scanline_sprite_row_from_index(scanline, line->sprite_index[i], &row) == 0u){
			continue;
		}
		out_rows[count] = row;
		count = (u8)(count + 1u);
	}
	return count;
}

const JoustVideoMode3LikeScanlineSpriteRow *JoustVideoMode3Like_BuildScanlineSpriteRowsToInternalBuffer(u8 scanline)
{
	s_scanline_sprite_row_count = JoustVideoMode3Like_BuildScanlineSpriteRows(scanline, s_scanline_sprite_rows, JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE);
	if(s_scanline_sprite_row_count < JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE){
		memset(&s_scanline_sprite_rows[s_scanline_sprite_row_count], 0, (size_t)(JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE - s_scanline_sprite_row_count) * sizeof(s_scanline_sprite_rows[0]));
	}
	return s_scanline_sprite_rows;
}

const JoustVideoMode3LikeScanlineSpriteRow *JoustVideoMode3Like_GetScanlineSpriteRowBuffer(void)
{
	return s_scanline_sprite_rows;
}

u8 JoustVideoMode3Like_GetScanlineSpriteRowCount(void)
{
	return s_scanline_sprite_row_count;
}

static void render_scanline_background(u8 scanline, u8 *out_pixels)
{
	u8 x;

	for(x = 0u; x < JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT; x++){
		out_pixels[x] = JoustVideoMode3Like_ReadBackgroundPixel(x, scanline);
	}
}

static void render_scanline_sprite_cell(const JoustUzeboxSprite *sprite, u8 local_y, u8 *out_pixels)
{
	u8 local_x;

	for(local_x = 0u; local_x < JOUST_VM3LIKE_PIXELS_PER_TILE; local_x++){
		u16 screen_x = (u16)sprite->x + local_x;
		u8 color;

		if(screen_x >= JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT){
			continue;
		}
		color = JoustVideoMode3Like_ReadSpritePixel(sprite, local_x, local_y);
		if(color != 0u){
			out_pixels[screen_x] = color;
		}
	}
}

void JoustVideoMode3Like_RenderScanline(u8 scanline, u8 *out_pixels)
{
	const JoustVideoMode3LikeScanlineSprites *line;
	u8 i;

	if(out_pixels == 0){
		return;
	}
	if(scanline >= JOUST_VM3LIKE_SCANLINE_COUNT){
		memset(out_pixels, 0, JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT);
		return;
	}
	render_scanline_background(scanline, out_pixels);
	line = &s_scanline_sprites[scanline];
	for(i = 0u; i < line->count; i++){
		u8 sprite_index = line->sprite_index[i];
		const JoustUzeboxSprite *sprite;
		u8 local_y;

		if(sprite_index >= s_stats.sprite_count){
			continue;
		}
		sprite = &s_sprites[sprite_index];
		if(scanline < sprite->y){
			continue;
		}
		local_y = (u8)(scanline - sprite->y);
		if(local_y >= JOUST_VM3LIKE_PIXELS_PER_TILE){
			continue;
		}
		render_scanline_sprite_cell(sprite, local_y, out_pixels);
	}
}

const u8 *JoustVideoMode3Like_RenderScanlineToInternalBuffer(u8 scanline)
{
	JoustVideoMode3Like_RenderScanline(scanline, s_scanline_pixels);
	return s_scanline_pixels;
}

const u8 *JoustVideoMode3Like_GetScanlinePixelBuffer(void)
{
	return s_scanline_pixels;
}

void JoustVideoMode3Like_PackPixels4bpp(const u8 *pixels, u8 *out_packed)
{
	u8 i;

	if(pixels == 0 || out_packed == 0){
		return;
	}
	for(i = 0u; i < JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT; i++){
		u8 left = (u8)(pixels[(u8)(i << 1u)] & 0x0Fu);
		u8 right = (u8)(pixels[(u8)((i << 1u) + 1u)] & 0x0Fu);
		out_packed[i] = (u8)((left << 4u) | right);
	}
}

static void render_scanline_packed_background_direct(u8 scanline, u8 *out_packed)
{
	u8 tile_row = (u8)(scanline >> 3u);
	u8 tile_y = (u8)(scanline & 7u);
	u8 tile_col;

	for(tile_col = 0u; tile_col < JOUST_VM3LIKE_TILE_COLUMNS; tile_col++){
		u8 tile = s_tile_vram[((u16)tile_row * JOUST_VM3LIKE_TILE_COLUMNS) + tile_col];
		u8 dst = (u8)(tile_col << 2u);
		u8 byte_col;
		for(byte_col = 0u; byte_col < 4u; byte_col++){
			u8 encoded = JoustVideoMode3Like_ReadTilePackedByte(JOUST_UZEBOX_ASSET_BANK_BG, tile, tile_y, byte_col);
			u8 standard = JOUST_VM3LIKE_READ_ASSET_BYTE(&JoustUzeboxMode13ExtendedToStandard[encoded]);
			/* The legacy packed scanline helpers keep their high-nibble-first contract. */
			out_packed[(u8)(dst + byte_col)] = (u8)((standard << 4u) | (standard >> 4u));
		}
	}
}

static u8 read_sprite_row_pixel(const JoustVideoMode3LikeScanlineSpriteRow *row, u8 pixel_offset)
{
	u8 local_x;

	if(row == 0 || pixel_offset >= row->pixel_count){
		return 0u;
	}
	local_x = (u8)(row->local_x + pixel_offset);
	if((row->flags & JOUST_UZEBOX_FLAG_FLIP_X) != 0u){
		local_x = (u8)(7u - local_x);
	}
	return JoustVideoMode3Like_ReadTilePixel(row->tile_bank, row->tile, local_x, row->local_y);
}

u8 JoustVideoMode3Like_BuildScanlineSpriteSpan(const JoustVideoMode3LikeScanlineSpriteRow *row, JoustVideoMode3LikeScanlineSpriteSpan *out_span)
{
	u16 last_x;
	u8 i;

	if(out_span == 0){
		return 0u;
	}
	memset(out_span, 0, sizeof(*out_span));
	if(row == 0 || row->pixel_count == 0u || row->screen_x >= JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT){
		return 0u;
	}

	last_x = (u16)((u16)row->screen_x + row->pixel_count - 1u);
	if(last_x >= JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT){
		last_x = (u16)(JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT - 1u);
	}
	out_span->screen_byte = (u8)(row->screen_x >> 1u);
	out_span->byte_count = (u8)((u8)(last_x >> 1u) - out_span->screen_byte + 1u);
	if(out_span->byte_count > JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES){
		out_span->byte_count = JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES;
	}

	for(i = 0u; i < row->pixel_count; i++){
		u8 screen_x = (u8)(row->screen_x + i);
		u8 byte_offset;
		u8 color;
		u8 nibble_mask;

		if(screen_x >= JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT){
			break;
		}
		byte_offset = (u8)((u8)(screen_x >> 1u) - out_span->screen_byte);
		if(byte_offset >= out_span->byte_count || byte_offset >= JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES){
			continue;
		}
		color = read_sprite_row_pixel(row, i);
		if(color == 0u){
			continue;
		}
		color = (u8)(color & 0x0Fu);
		if((screen_x & 1u) == 0u){
			nibble_mask = 0xF0u;
			out_span->mask[byte_offset] = (u8)(out_span->mask[byte_offset] | nibble_mask);
			out_span->data[byte_offset] = (u8)((out_span->data[byte_offset] & 0x0Fu) | (color << 4u));
		}else{
			nibble_mask = 0x0Fu;
			out_span->mask[byte_offset] = (u8)(out_span->mask[byte_offset] | nibble_mask);
			out_span->data[byte_offset] = (u8)((out_span->data[byte_offset] & 0xF0u) | color);
		}
	}
	return 1u;
}

static u8 compact_sprite_span_encoded_size(const JoustVideoMode3LikeScanlineSpriteSpan *span)
{
	if(span == 0 || span->byte_count == 0u || span->byte_count > JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES){
		return 0u;
	}
	return (u8)(JOUST_VM3LIKE_COMPACT_SPRITE_SPAN_HEADER_BYTES + ((u8)span->byte_count << 1u));
}

u8 JoustVideoMode3Like_WriteCompactSpriteSpan(const JoustVideoMode3LikeScanlineSpriteSpan *span, u8 *out_bytes, u8 max_bytes)
{
	u8 needed;
	u8 i;

	needed = compact_sprite_span_encoded_size(span);
	if(needed == 0u || out_bytes == 0 || max_bytes < needed){
		return 0u;
	}
	out_bytes[0] = span->screen_byte;
	out_bytes[1] = span->byte_count;
	for(i = 0u; i < span->byte_count; i++){
		out_bytes[(u8)(JOUST_VM3LIKE_COMPACT_SPRITE_SPAN_HEADER_BYTES + i)] = span->data[i];
		out_bytes[(u8)(JOUST_VM3LIKE_COMPACT_SPRITE_SPAN_HEADER_BYTES + span->byte_count + i)] = span->mask[i];
	}
	return needed;
}

u8 JoustVideoMode3Like_ReadCompactSpriteSpan(const u8 *bytes, u8 byte_count, JoustVideoMode3LikeScanlineSpriteSpan *out_span)
{
	u8 needed;
	u8 span_bytes;
	u8 i;

	if(bytes == 0 || out_span == 0 || byte_count < JOUST_VM3LIKE_COMPACT_SPRITE_SPAN_HEADER_BYTES){
		return 0u;
	}
	memset(out_span, 0, sizeof(*out_span));
	span_bytes = bytes[1];
	if(span_bytes == 0u || span_bytes > JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES){
		return 0u;
	}
	needed = (u8)(JOUST_VM3LIKE_COMPACT_SPRITE_SPAN_HEADER_BYTES + ((u8)span_bytes << 1u));
	if(byte_count < needed){
		return 0u;
	}
	out_span->screen_byte = bytes[0];
	out_span->byte_count = span_bytes;
	for(i = 0u; i < span_bytes; i++){
		out_span->data[i] = bytes[(u8)(JOUST_VM3LIKE_COMPACT_SPRITE_SPAN_HEADER_BYTES + i)];
		out_span->mask[i] = bytes[(u8)(JOUST_VM3LIKE_COMPACT_SPRITE_SPAN_HEADER_BYTES + span_bytes + i)];
	}
	return needed;
}

u8 JoustVideoMode3Like_ApplyCompactSpriteSpan(const u8 *bytes, u8 byte_count, u8 *out_packed)
{
	u8 span_bytes;
	u8 needed;
	u8 screen_byte;
	u8 i;

	if(bytes == 0 || out_packed == 0 || byte_count < JOUST_VM3LIKE_COMPACT_SPRITE_SPAN_HEADER_BYTES){
		return 0u;
	}
	span_bytes = bytes[1];
	if(span_bytes == 0u || span_bytes > JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES){
		return 0u;
	}
	needed = (u8)(JOUST_VM3LIKE_COMPACT_SPRITE_SPAN_HEADER_BYTES + ((u8)span_bytes << 1u));
	if(byte_count < needed){
		return 0u;
	}
	screen_byte = bytes[0];
	for(i = 0u; i < span_bytes; i++){
		u8 dst = (u8)(screen_byte + i);
		u8 data;
		u8 mask;

		if(dst >= JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT){
			break;
		}
		data = bytes[(u8)(JOUST_VM3LIKE_COMPACT_SPRITE_SPAN_HEADER_BYTES + i)];
		mask = bytes[(u8)(JOUST_VM3LIKE_COMPACT_SPRITE_SPAN_HEADER_BYTES + span_bytes + i)];
		out_packed[dst] = (u8)((out_packed[dst] & (u8)(~mask)) | (data & mask));
	}
	return needed;
}

void JoustVideoMode3Like_ApplyScanlineSpriteSpan(const JoustVideoMode3LikeScanlineSpriteSpan *span, u8 *out_packed)
{
	u8 i;

	if(span == 0 || out_packed == 0){
		return;
	}
	for(i = 0u; i < span->byte_count && i < JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES; i++){
		u8 dst = (u8)(span->screen_byte + i);
		u8 mask;

		if(dst >= JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT){
			break;
		}
		mask = span->mask[i];
		out_packed[dst] = (u8)((out_packed[dst] & (u8)(~mask)) | (span->data[i] & mask));
	}
}

static u8 scanline_sprite_span_has_mask(const JoustVideoMode3LikeScanlineSpriteSpan *span)
{
	u8 i;

	if(span == 0){
		return 0u;
	}
	for(i = 0u; i < span->byte_count && i < JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES; i++){
		if(span->mask[i] != 0u){
			return 1u;
		}
	}
	return 0u;
}

u8 JoustVideoMode3Like_BuildScanlineSpriteSpans(u8 scanline, JoustVideoMode3LikeScanlineSpriteSpan *out_spans, u8 max_spans)
{
	const JoustVideoMode3LikeScanlineSpriteRow *rows;
	u8 row_count;
	u8 i;
	u8 count = 0u;

	if(out_spans == 0 || max_spans == 0u || scanline >= JOUST_VM3LIKE_SCANLINE_COUNT){
		return 0u;
	}
	rows = JoustVideoMode3Like_BuildScanlineSpriteRowsToInternalBuffer(scanline);
	row_count = JoustVideoMode3Like_GetScanlineSpriteRowCount();
	for(i = 0u; i < row_count && count < max_spans; i++){
		JoustVideoMode3LikeScanlineSpriteSpan span;

		if(JoustVideoMode3Like_BuildScanlineSpriteSpan(&rows[i], &span) == 0u){
			continue;
		}
		if(scanline_sprite_span_has_mask(&span) == 0u){
			continue;
		}
		out_spans[count] = span;
		count = (u8)(count + 1u);
	}
	return count;
}

const JoustVideoMode3LikeScanlineSpriteSpan *JoustVideoMode3Like_BuildScanlineSpriteSpansToInternalBuffer(u8 scanline)
{
	s_scanline_sprite_span_count = JoustVideoMode3Like_BuildScanlineSpriteSpans(scanline, s_scanline_sprite_spans, JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE);
	if(s_scanline_sprite_span_count < JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE){
		memset(&s_scanline_sprite_spans[s_scanline_sprite_span_count], 0, (size_t)(JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE - s_scanline_sprite_span_count) * sizeof(s_scanline_sprite_spans[0]));
	}
	return s_scanline_sprite_spans;
}

const JoustVideoMode3LikeScanlineSpriteSpan *JoustVideoMode3Like_GetScanlineSpriteSpanBuffer(void)
{
	return s_scanline_sprite_spans;
}

u8 JoustVideoMode3Like_GetScanlineSpriteSpanCount(void)
{
	return s_scanline_sprite_span_count;
}


u16 JoustVideoMode3Like_RebuildFrameSpriteSpanCommands(void)
{
#if JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM
	u16 scanline;

	clear_frame_sprite_span_commands();
	for(scanline = 0u; scanline < JOUST_VM3LIKE_SCANLINE_COUNT; scanline++){
		JoustVideoMode3LikeScanlineSpriteSpan spans[JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE];
		JoustVideoMode3LikeScanlineSpanRange *range = &s_scanline_sprite_span_ranges[scanline];
		u8 span_count;
		u8 i;

		range->start = s_frame_sprite_span_count;
		span_count = JoustVideoMode3Like_BuildScanlineSpriteSpans((u8)scanline, spans, JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE);
		for(i = 0u; i < span_count; i++){
			if(s_frame_sprite_span_count >= JOUST_VM3LIKE_MAX_FRAME_SPRITE_SPANS){
				range->overflow_count = (u8)(range->overflow_count + 1u);
				s_frame_sprite_span_overflow_count = (u16)(s_frame_sprite_span_overflow_count + 1u);
				continue;
			}
			s_frame_sprite_spans[s_frame_sprite_span_count] = spans[i];
			s_frame_sprite_span_count = (u16)(s_frame_sprite_span_count + 1u);
			range->count = (u8)(range->count + 1u);
		}
	}
	s_stats.frame_sprite_span_count = s_frame_sprite_span_count;
	s_stats.frame_sprite_span_overflow_count = s_frame_sprite_span_overflow_count;
	s_stats.frame_sprite_span_command_bytes = (u32)s_frame_sprite_span_count * (u32)JOUST_VM3LIKE_SPRITE_SPAN_COMMAND_BYTES;
	s_stats.scanline_span_range_bytes = (u16)((u16)JOUST_VM3LIKE_SCANLINE_COUNT * JOUST_VM3LIKE_SCANLINE_SPAN_RANGE_BYTES);
	s_stats.frame_span_stream_bytes = s_stats.frame_sprite_span_command_bytes + s_stats.scanline_span_range_bytes;
	return s_frame_sprite_span_count;
#else
	clear_frame_sprite_span_commands();
	s_stats.frame_sprite_span_count = 0u;
	s_stats.frame_sprite_span_overflow_count = 0u;
	s_stats.frame_sprite_span_command_bytes = 0u;
	s_stats.scanline_span_range_bytes = 0u;
	s_stats.frame_span_stream_bytes = 0u;
	return 0u;
#endif
}

u16 JoustVideoMode3Like_RebuildFrameSpriteSpanByteStream(void)
{
#if JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM
	u16 scanline;

	s_frame_sprite_span_byte_stream_used = 0u;
	s_frame_sprite_span_byte_stream_overflow_count = 0u;
	memset(s_frame_sprite_span_byte_stream, 0, sizeof(s_frame_sprite_span_byte_stream));
	memset(s_scanline_sprite_span_byte_ranges, 0, sizeof(s_scanline_sprite_span_byte_ranges));
	memset(s_scanline_sprite_compact_byte_ranges, 0, sizeof(s_scanline_sprite_compact_byte_ranges));
	for(scanline = 0u; scanline < JOUST_VM3LIKE_SCANLINE_COUNT; scanline++){
		const JoustVideoMode3LikeScanlineSpanRange *source_range = &s_scanline_sprite_span_ranges[scanline];
		JoustVideoMode3LikeScanlineCompactSpanRange *byte_range = &s_scanline_sprite_span_byte_ranges[scanline];
		JoustVideoMode3LikeScanlineCompactByteRange *hot_range = &s_scanline_sprite_compact_byte_ranges[scanline];
		u8 i;

		byte_range->start = s_frame_sprite_span_byte_stream_used;
		hot_range->start = s_frame_sprite_span_byte_stream_used;
		byte_range->overflow_count = source_range->overflow_count;
		for(i = 0u; i < source_range->count; i++){
			const JoustVideoMode3LikeScanlineSpriteSpan *span = &s_frame_sprite_spans[(u16)(source_range->start + i)];
			u8 needed = compact_sprite_span_encoded_size(span);
			u16 available;
			u8 write_max;
			u8 wrote;

			if(needed == 0u){
				continue;
			}
			if(s_frame_sprite_span_byte_stream_used >= JOUST_VM3LIKE_FRAME_COMPACT_SPAN_STREAM_CAPACITY){
				byte_range->overflow_count = (u8)(byte_range->overflow_count + 1u);
				s_frame_sprite_span_byte_stream_overflow_count = (u16)(s_frame_sprite_span_byte_stream_overflow_count + 1u);
				continue;
			}
			available = (u16)(JOUST_VM3LIKE_FRAME_COMPACT_SPAN_STREAM_CAPACITY - s_frame_sprite_span_byte_stream_used);
			if(available < needed){
				byte_range->overflow_count = (u8)(byte_range->overflow_count + 1u);
				s_frame_sprite_span_byte_stream_overflow_count = (u16)(s_frame_sprite_span_byte_stream_overflow_count + 1u);
				continue;
			}
			write_max = available > JOUST_VM3LIKE_MAX_COMPACT_SPRITE_SPAN_BYTES ? JOUST_VM3LIKE_MAX_COMPACT_SPRITE_SPAN_BYTES : (u8)available;
			wrote = JoustVideoMode3Like_WriteCompactSpriteSpan(span, &s_frame_sprite_span_byte_stream[s_frame_sprite_span_byte_stream_used], write_max);
			if(wrote == 0u){
				byte_range->overflow_count = (u8)(byte_range->overflow_count + 1u);
				s_frame_sprite_span_byte_stream_overflow_count = (u16)(s_frame_sprite_span_byte_stream_overflow_count + 1u);
				continue;
			}
			s_frame_sprite_span_byte_stream_used = (u16)(s_frame_sprite_span_byte_stream_used + wrote);
			byte_range->byte_count = (u16)(byte_range->byte_count + wrote);
			hot_range->byte_count = byte_range->byte_count;
			byte_range->span_count = (u8)(byte_range->span_count + 1u);
		}
	}
	s_stats.frame_sprite_span_byte_stream_used = s_frame_sprite_span_byte_stream_used;
	s_stats.frame_sprite_span_byte_stream_overflow_count = s_frame_sprite_span_byte_stream_overflow_count;
	s_stats.frame_sprite_span_compact_bytes = s_frame_sprite_span_byte_stream_used;
	s_stats.scanline_compact_span_range_bytes = (u16)((u16)JOUST_VM3LIKE_SCANLINE_COUNT * JOUST_VM3LIKE_SCANLINE_COMPACT_SPAN_RANGE_BYTES);
	s_stats.scanline_compact_byte_range_bytes = (u16)((u16)JOUST_VM3LIKE_SCANLINE_COUNT * JOUST_VM3LIKE_SCANLINE_COMPACT_BYTE_RANGE_BYTES);
	s_stats.frame_compact_span_stream_bytes = s_stats.frame_sprite_span_compact_bytes + s_stats.scanline_compact_span_range_bytes;
	s_stats.frame_compact_render_stream_bytes = s_stats.frame_sprite_span_compact_bytes + s_stats.scanline_compact_byte_range_bytes;
	return s_frame_sprite_span_byte_stream_used;
#else
	s_frame_sprite_span_byte_stream_used = 0u;
	s_frame_sprite_span_byte_stream_overflow_count = 0u;
	s_stats.frame_sprite_span_byte_stream_used = 0u;
	s_stats.frame_sprite_span_byte_stream_overflow_count = 0u;
	s_stats.frame_sprite_span_compact_bytes = 0u;
	s_stats.scanline_compact_span_range_bytes = 0u;
	s_stats.scanline_compact_byte_range_bytes = 0u;
	s_stats.frame_compact_span_stream_bytes = 0u;
	s_stats.frame_compact_render_stream_bytes = 0u;
	return 0u;
#endif
}

const JoustVideoMode3LikeScanlineSpriteSpan *JoustVideoMode3Like_GetFrameSpriteSpanBuffer(void)
{
#if JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM
	return s_frame_sprite_spans;
#else
	return 0;
#endif
}

const u8 *JoustVideoMode3Like_GetFrameSpriteSpanByteStreamBuffer(void)
{
#if JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM
	return s_frame_sprite_span_byte_stream;
#else
	return 0;
#endif
}

u16 JoustVideoMode3Like_GetFrameSpriteSpanCount(void)
{
	return s_frame_sprite_span_count;
}

u16 JoustVideoMode3Like_GetFrameSpriteSpanOverflowCount(void)
{
	return s_frame_sprite_span_overflow_count;
}

u16 JoustVideoMode3Like_GetFrameSpriteSpanByteStreamBytesUsed(void)
{
	return s_frame_sprite_span_byte_stream_used;
}

u16 JoustVideoMode3Like_GetFrameSpriteSpanByteStreamOverflowCount(void)
{
	return s_frame_sprite_span_byte_stream_overflow_count;
}

const JoustVideoMode3LikeScanlineSpanRange *JoustVideoMode3Like_GetScanlineSpriteSpanRange(u8 scanline)
{
	if(scanline >= JOUST_VM3LIKE_SCANLINE_COUNT){
		return 0;
	}
#if JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM
	return &s_scanline_sprite_span_ranges[scanline];
#else
	return 0;
#endif
}

const JoustVideoMode3LikeScanlineCompactSpanRange *JoustVideoMode3Like_GetScanlineSpriteSpanByteRange(u8 scanline)
{
	if(scanline >= JOUST_VM3LIKE_SCANLINE_COUNT){
		return 0;
	}
#if JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM
	return &s_scanline_sprite_span_byte_ranges[scanline];
#else
	return 0;
#endif
}

const JoustVideoMode3LikeScanlineCompactByteRange *JoustVideoMode3Like_GetScanlineSpriteCompactByteRange(u8 scanline)
{
	if(scanline >= JOUST_VM3LIKE_SCANLINE_COUNT){
		return 0;
	}
#if JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM
	return &s_scanline_sprite_compact_byte_ranges[scanline];
#else
	return 0;
#endif
}

void JoustVideoMode3Like_RenderScanlinePackedFromSpans(u8 scanline, const JoustVideoMode3LikeScanlineSpriteSpan *spans, u8 span_count, u8 *out_packed)
{
	u8 i;

	if(out_packed == 0){
		return;
	}
	if(scanline >= JOUST_VM3LIKE_SCANLINE_COUNT){
		memset(out_packed, 0, JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT);
		return;
	}
	render_scanline_packed_background_direct(scanline, out_packed);
	if(spans == 0 || span_count == 0u){
		return;
	}
	if(span_count > JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE){
		span_count = JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE;
	}
	for(i = 0u; i < span_count; i++){
		JoustVideoMode3Like_ApplyScanlineSpriteSpan(&spans[i], out_packed);
	}
}

void JoustVideoMode3Like_RenderScanlinePackedFromFrameSpans(u8 scanline, u8 *out_packed)
{
#if JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM
	const JoustVideoMode3LikeScanlineSpanRange *range;

	if(out_packed == 0){
		return;
	}
	if(scanline >= JOUST_VM3LIKE_SCANLINE_COUNT){
		memset(out_packed, 0, JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT);
		return;
	}
	range = JoustVideoMode3Like_GetScanlineSpriteSpanRange(scanline);
	if(range == 0 || range->count == 0u || range->start >= s_frame_sprite_span_count){
		JoustVideoMode3Like_RenderScanlinePackedFromSpans(scanline, 0, 0u, out_packed);
		return;
	}
	JoustVideoMode3Like_RenderScanlinePackedFromSpans(scanline, &s_frame_sprite_spans[range->start], range->count, out_packed);
#else
	JoustVideoMode3Like_RenderScanlinePackedDirect(scanline, out_packed);
#endif
}

static void render_scanline_packed_from_compact_bytes(u8 scanline, const u8 *bytes, u16 byte_count, u8 span_count, u8 enforce_span_count, u8 *out_packed)
{
	u16 consumed = 0u;
	u8 spans_read = 0u;

	if(out_packed == 0){
		return;
	}
	if(scanline >= JOUST_VM3LIKE_SCANLINE_COUNT){
		memset(out_packed, 0, JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT);
		return;
	}
	render_scanline_packed_background_direct(scanline, out_packed);
	if(bytes == 0 || byte_count == 0u){
		return;
	}
	if(enforce_span_count != 0u && span_count == 0u){
		return;
	}
	while(consumed < byte_count){
		u16 remaining;
		u8 read_max;
		u8 read;

		if(enforce_span_count != 0u && spans_read >= span_count){
			break;
		}
		remaining = (u16)(byte_count - consumed);
		read_max = remaining > 255u ? 255u : (u8)remaining;
		read = JoustVideoMode3Like_ApplyCompactSpriteSpan(&bytes[consumed], read_max, out_packed);
		if(read == 0u){
			break;
		}
		consumed = (u16)(consumed + read);
		spans_read = (u8)(spans_read + 1u);
	}
}

void JoustVideoMode3Like_RenderScanlinePackedFromCompactBytes(u8 scanline, const u8 *bytes, u16 byte_count, u8 *out_packed)
{
	render_scanline_packed_from_compact_bytes(scanline, bytes, byte_count, 0u, 0u, out_packed);
}

void JoustVideoMode3Like_RenderScanlinePackedFromCompactSpans(u8 scanline, const u8 *bytes, u16 byte_count, u8 span_count, u8 *out_packed)
{
	render_scanline_packed_from_compact_bytes(scanline, bytes, byte_count, span_count, 1u, out_packed);
}

void JoustVideoMode3Like_RenderScanlinePackedFromCompactFrameSpans(u8 scanline, u8 *out_packed)
{
#if JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM
	const JoustVideoMode3LikeScanlineCompactByteRange *range;
	u16 byte_count;

	if(out_packed == 0){
		return;
	}
	if(scanline >= JOUST_VM3LIKE_SCANLINE_COUNT){
		memset(out_packed, 0, JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT);
		return;
	}
	range = JoustVideoMode3Like_GetScanlineSpriteCompactByteRange(scanline);
	if(range == 0 || range->byte_count == 0u || range->start >= s_frame_sprite_span_byte_stream_used){
		JoustVideoMode3Like_RenderScanlinePackedFromCompactBytes(scanline, 0, 0u, out_packed);
		return;
	}
	byte_count = range->byte_count;
	if(byte_count > (u16)(s_frame_sprite_span_byte_stream_used - range->start)){
		byte_count = (u16)(s_frame_sprite_span_byte_stream_used - range->start);
	}
	JoustVideoMode3Like_RenderScanlinePackedFromCompactBytes(scanline, &s_frame_sprite_span_byte_stream[range->start], byte_count, out_packed);
#else
	JoustVideoMode3Like_RenderScanlinePackedDirect(scanline, out_packed);
#endif
}

void JoustVideoMode3Like_RenderScanlinePackedDirect(u8 scanline, u8 *out_packed)
{
	const JoustVideoMode3LikeScanlineSpriteSpan *spans;
	u8 span_count;

	if(out_packed == 0){
		return;
	}
	if(scanline >= JOUST_VM3LIKE_SCANLINE_COUNT){
		memset(out_packed, 0, JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT);
		s_scanline_sprite_row_count = 0u;
		s_scanline_sprite_span_count = 0u;
		return;
	}
	spans = JoustVideoMode3Like_BuildScanlineSpriteSpansToInternalBuffer(scanline);
	span_count = JoustVideoMode3Like_GetScanlineSpriteSpanCount();
	JoustVideoMode3Like_RenderScanlinePackedFromSpans(scanline, spans, span_count, out_packed);
}

void JoustVideoMode3Like_RenderScanlinePacked(u8 scanline, u8 *out_packed)
{
	JoustVideoMode3Like_RenderScanlinePackedFromCompactFrameSpans(scanline, out_packed);
}

const u8 *JoustVideoMode3Like_RenderScanlinePackedDirectToInternalBuffer(u8 scanline)
{
	JoustVideoMode3Like_RenderScanlinePackedDirect(scanline, s_scanline_packed);
	return s_scanline_packed;
}

const u8 *JoustVideoMode3Like_RenderScanlinePackedToInternalBuffer(u8 scanline)
{
	JoustVideoMode3Like_RenderScanlinePacked(scanline, s_scanline_packed);
	return s_scanline_packed;
}

const u8 *JoustVideoMode3Like_GetScanlinePackedBuffer(void)
{
	return s_scanline_packed;
}

void JoustVideoMode3Like_Init(void)
{
	JoustUzebox_ClearFrame(&s_backend_frame);
	memset(s_tile_vram, 0, sizeof(s_tile_vram));
	memset(s_dirty_tiles, 0, sizeof(s_dirty_tiles));
	reset_dirty_region();
	clear_vram_update_commands();
	s_force_full_dirty = 1u;
	memset(s_sprites, 0, sizeof(s_sprites));
	memset(s_scanline_sprites, 0, sizeof(s_scanline_sprites));
	memset(s_scanline_sprite_rows, 0, sizeof(s_scanline_sprite_rows));
	s_scanline_sprite_row_count = 0u;
	memset(s_scanline_sprite_spans, 0, sizeof(s_scanline_sprite_spans));
	s_scanline_sprite_span_count = 0u;
	clear_frame_sprite_span_commands();
	memset(s_scanline_pixels, 0, sizeof(s_scanline_pixels));
	memset(s_scanline_packed, 0, sizeof(s_scanline_packed));
	memset(s_scanline_cost, 0, sizeof(s_scanline_cost));
	memset(&s_cost_estimate, 0, sizeof(s_cost_estimate));
	memset(&s_stats, 0, sizeof(s_stats));
	s_stats.tile_columns = JOUST_VM3LIKE_TILE_COLUMNS;
	s_stats.tile_rows = JOUST_VM3LIKE_TILE_ROWS;
	s_stats.generated_bank_count = JOUST_UZEBOX_GENERATED_BANK_COUNT;
}

void JoustVideoMode3Like_BuildFrame(void)
{
	JoustUzebox_BuildFrame(&s_backend_frame);
	linearize_tilemap();
	copy_sprite_cells();
	update_stats();
	JoustVideoMode3Like_RebuildScanlineLists();
	update_scanline_stats();
	JoustVideoMode3Like_RebuildFrameSpriteSpanCommands();
	JoustVideoMode3Like_RebuildFrameSpriteSpanByteStream();
	JoustVideoMode3Like_RebuildCostEstimate();
}

void JoustVideoMode3Like_BuildAndPresent(void)
{
	JoustVideoMode3Like_BuildFrame();
	JoustVideoMode3Like_PresentFrame();
}

void JoustVideoMode3Like_PresentFrame(void)
{
	JoustVideoMode3Like_PlatformPresent(s_tile_vram, s_sprites, s_stats.sprite_count, &s_stats);
}

const u8 *JoustVideoMode3Like_GetTileVram(void)
{
	return s_tile_vram;
}

const u8 *JoustVideoMode3Like_GetDirtyTiles(void)
{
	return s_dirty_tiles;
}

const JoustVideoMode3LikeDirtyRegion *JoustVideoMode3Like_GetDirtyRegion(void)
{
	return &s_dirty_region;
}

u8 JoustVideoMode3Like_IsTileDirty(u8 col, u8 row)
{
	u16 index;

	if(col >= JOUST_VM3LIKE_TILE_COLUMNS || row >= JOUST_VM3LIKE_TILE_ROWS){
		return 0u;
	}
	index = (u16)(((u16)row * JOUST_VM3LIKE_TILE_COLUMNS) + col);
	return s_dirty_tiles[index];
}

void JoustVideoMode3Like_RebuildVramUpdateCommands(void)
{
	u16 index;

	clear_vram_update_commands();
	for(index = 0u; index < JOUST_VM3LIKE_TILE_COUNT; index++){
		if(s_dirty_tiles[index] != 0u){
			append_vram_update_command(index);
		}
	}
	sync_dirty_stats();
}

const JoustVideoMode3LikeVramUpdateCommand *JoustVideoMode3Like_GetVramUpdateCommands(void)
{
	return s_vram_update_commands;
}

u16 JoustVideoMode3Like_GetVramUpdateCount(void)
{
	return s_vram_update_count;
}

u16 JoustVideoMode3Like_GetVramUpdateOverflowCount(void)
{
	return s_vram_update_overflow_count;
}

void JoustVideoMode3Like_ApplyVramUpdateCommands(u8 *dst_tile_vram, u16 dst_tile_count)
{
	u16 i;

	if(dst_tile_vram == 0){
		return;
	}
	for(i = 0u; i < s_vram_update_count; i++){
		u16 tile_index = s_vram_update_commands[i].tile_index;
		if(tile_index < dst_tile_count){
			dst_tile_vram[tile_index] = s_vram_update_commands[i].tile_id;
		}
	}
}

const JoustUzeboxSprite *JoustVideoMode3Like_GetSprites(void)
{
	return s_sprites;
}

u8 JoustVideoMode3Like_GetSpriteCount(void)
{
	return s_stats.sprite_count;
}

const JoustVideoMode3LikeStats *JoustVideoMode3Like_GetStats(void)
{
	return &s_stats;
}

const JoustUzeboxFrame *JoustVideoMode3Like_GetBackendFrame(void)
{
	return &s_backend_frame;
}

#if defined(__GNUC__)
__attribute__((weak))
#endif
void JoustVideoMode3Like_PlatformPresent(const u8 *tile_vram, const JoustUzeboxSprite *sprites, u8 sprite_count, const JoustVideoMode3LikeStats *stats)
{
	(void)tile_vram;
	(void)sprites;
	(void)sprite_count;
	(void)stats;
}


const JoustVideoMode3LikeScanlineSprites *JoustVideoMode3Like_GetScanlineSprites(u8 scanline)
{
	if(scanline >= JOUST_VM3LIKE_SCANLINE_COUNT){
		return 0;
	}
	return &s_scanline_sprites[scanline];
}
