#ifndef JOUST_VIDEO_MODE3LIKE_H
#define JOUST_VIDEO_MODE3LIKE_H

#include "joust7800_types.h"
#include "joust_uzebox_backend.h"

#ifndef JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM
#if defined(__AVR__)
#define JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM 0
#else
#define JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM 1
#endif
#endif

#define JOUST_VM3LIKE_TILE_COLUMNS JOUST_UZEBOX_TILE_COLUMNS
#define JOUST_VM3LIKE_TILE_ROWS JOUST_UZEBOX_TILE_ROWS
#define JOUST_VM3LIKE_TILE_COUNT (JOUST_VM3LIKE_TILE_COLUMNS * JOUST_VM3LIKE_TILE_ROWS)
#define JOUST_VM3LIKE_MAX_SPRITES JOUST_UZEBOX_MAX_SPRITES
#define JOUST_VM3LIKE_BYTES_PER_TILE 32u
#define JOUST_VM3LIKE_PIXELS_PER_TILE 8u
#define JOUST_VM3LIKE_SCANLINE_COUNT JOUST_UZEBOX_SCREEN_HEIGHT_PIXELS
#define JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT JOUST_UZEBOX_SCREEN_WIDTH_PIXELS
#define JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT (JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT / 2u)
#define JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE 16u
#define JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES 5u
#define JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE
#define JOUST_VM3LIKE_MAX_FRAME_SPRITE_SPANS (JOUST_VM3LIKE_MAX_SPRITES * JOUST_VM3LIKE_PIXELS_PER_TILE)
#define JOUST_VM3LIKE_SPRITE_SPAN_COMMAND_BYTES (2u + (JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES * 2u))
#define JOUST_VM3LIKE_COMPACT_SPRITE_SPAN_HEADER_BYTES 2u
#define JOUST_VM3LIKE_MAX_COMPACT_SPRITE_SPAN_BYTES (JOUST_VM3LIKE_COMPACT_SPRITE_SPAN_HEADER_BYTES + (JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES * 2u))
#define JOUST_VM3LIKE_SCANLINE_SPAN_RANGE_BYTES 4u
#define JOUST_VM3LIKE_SCANLINE_COMPACT_SPAN_RANGE_BYTES 6u
#define JOUST_VM3LIKE_SCANLINE_COMPACT_BYTE_RANGE_BYTES 4u
#define JOUST_VM3LIKE_FRAME_COMPACT_SPAN_STREAM_CAPACITY (JOUST_VM3LIKE_MAX_FRAME_SPRITE_SPANS * JOUST_VM3LIKE_MAX_COMPACT_SPRITE_SPAN_BYTES)
#define JOUST_VM3LIKE_MAX_VRAM_UPDATE_COMMANDS JOUST_VM3LIKE_TILE_COUNT
#define JOUST_VM3LIKE_BACKGROUND_PIXELS_PER_SCANLINE JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT

typedef struct JoustVideoMode3LikeDirtyRegion {
	u16 count;
	u8 min_col;
	u8 min_row;
	u8 max_col;
	u8 max_row;
} JoustVideoMode3LikeDirtyRegion;

typedef struct JoustVideoMode3LikeVramUpdateCommand {
	u16 tile_index;
	u8 tile_id;
} JoustVideoMode3LikeVramUpdateCommand;

typedef struct JoustVideoMode3LikeScanlineCost {
	u16 background_pixels;
	u16 sprite_pixel_tests;
	u16 sprite_opaque_pixels;
	u16 estimated_pixel_ops;
	u8 sprite_scanline_refs;
	u8 sprite_overflow_count;
	u8 sprite_span_count;
	u8 sprite_span_patch_bytes;
	u16 sprite_span_command_bytes;
	u16 sprite_span_compact_bytes;
} JoustVideoMode3LikeScanlineCost;

typedef struct JoustVideoMode3LikeCostEstimate {
	u32 background_pixels;
	u32 sprite_scanline_refs;
	u32 sprite_pixel_tests;
	u32 sprite_opaque_pixels;
	u32 sprite_span_count;
	u32 sprite_span_patch_bytes;
	u32 sprite_span_command_bytes;
	u32 sprite_span_compact_bytes;
	u32 frame_sprite_span_command_bytes;
	u32 frame_sprite_span_compact_bytes;
	u32 frame_span_stream_bytes;
	u32 frame_compact_span_stream_bytes;
	u32 frame_compact_render_stream_bytes;
	u32 estimated_pixel_ops;
	u32 packed_frame_bytes;
	u16 packed_scanline_bytes;
	u16 dirty_tile_count;
	u16 vram_update_count;
	u16 vram_update_overflow_count;
	u16 frame_sprite_span_count;
	u16 frame_sprite_span_overflow_count;
	u16 frame_sprite_span_byte_stream_used;
	u16 frame_sprite_span_byte_stream_overflow_count;
	u16 scanline_span_range_bytes;
	u16 scanline_compact_span_range_bytes;
	u16 scanline_compact_byte_range_bytes;
	u8 sprite_cell_count;
	u8 sprite_overflow_count;
	u16 max_scanline_pixel_ops;
	u16 max_scanline_sprite_pixel_tests;
	u16 max_scanline_sprite_span_command_bytes;
	u16 max_scanline_sprite_span_compact_bytes;
	u8 max_scanline_sprite_span_count;
	u8 max_scanline_sprite_span_patch_bytes;
	u8 busiest_scanline;
	u8 busiest_scanline_sprite_count;
	u8 costliest_scanline;
	u8 busiest_span_scanline;
	u8 busiest_compact_span_scanline;
	u8 scanline_overflow_count;
	u8 has_sprite_overflow;
	u8 has_scanline_overflow;
	u8 has_vram_update_overflow;
	u8 has_frame_sprite_span_overflow;
	u8 has_frame_sprite_span_byte_stream_overflow;
} JoustVideoMode3LikeCostEstimate;

typedef struct JoustVideoMode3LikeScanlineSprites {
	u8 count;
	u8 overflow_count;
	u8 sprite_index[JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE];
} JoustVideoMode3LikeScanlineSprites;

typedef struct JoustVideoMode3LikeScanlineSpriteRow {
	u8 sprite_index;
	u8 screen_x;
	u8 local_x;
	u8 local_y;
	u8 pixel_count;
	u8 tile;
	u8 tile_bank;
	u8 flags;
} JoustVideoMode3LikeScanlineSpriteRow;

typedef struct JoustVideoMode3LikeScanlineSpriteSpan {
	u8 screen_byte;
	u8 byte_count;
	u8 data[JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES];
	u8 mask[JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES];
} JoustVideoMode3LikeScanlineSpriteSpan;

typedef struct JoustVideoMode3LikeScanlineSpanRange {
	u16 start;
	u8 count;
	u8 overflow_count;
} JoustVideoMode3LikeScanlineSpanRange;

typedef struct JoustVideoMode3LikeScanlineCompactSpanRange {
	u16 start;
	u16 byte_count;
	u8 span_count;
	u8 overflow_count;
} JoustVideoMode3LikeScanlineCompactSpanRange;

typedef struct JoustVideoMode3LikeScanlineCompactByteRange {
	u16 start;
	u16 byte_count;
} JoustVideoMode3LikeScanlineCompactByteRange;

typedef struct JoustVideoMode3LikeStats {
	u8 tile_columns;
	u8 tile_rows;
	u8 sprite_count;
	u8 sprite_overflow_count;
	u8 source_view_sprite_count;
	u8 source_view_overflow_count;
	u8 highest_priority;
	u8 generated_bank_count;
	u8 max_scanline_sprites;
	u8 busiest_scanline;
	u8 busiest_scanline_sprite_count;
	u8 scanline_overflow_count;
	u16 dirty_tile_count;
	u8 dirty_min_col;
	u8 dirty_min_row;
	u8 dirty_max_col;
	u8 dirty_max_row;
	u16 vram_update_count;
	u16 vram_update_overflow_count;
	u16 frame_sprite_span_count;
	u16 frame_sprite_span_overflow_count;
	u16 frame_sprite_span_byte_stream_used;
	u16 frame_sprite_span_byte_stream_overflow_count;
	u16 scanline_span_range_bytes;
	u16 scanline_compact_span_range_bytes;
	u16 scanline_compact_byte_range_bytes;
	u32 estimated_pixel_ops;
	u32 estimated_sprite_pixel_tests;
	u32 sprite_span_count;
	u32 sprite_span_patch_bytes;
	u32 sprite_span_command_bytes;
	u32 sprite_span_compact_bytes;
	u32 frame_sprite_span_command_bytes;
	u32 frame_sprite_span_compact_bytes;
	u32 frame_span_stream_bytes;
	u32 frame_compact_span_stream_bytes;
	u32 frame_compact_render_stream_bytes;
	u32 packed_frame_bytes;
	u16 packed_scanline_bytes;
	u16 max_scanline_pixel_ops;
	u16 max_scanline_sprite_pixel_tests;
	u16 max_scanline_sprite_span_command_bytes;
	u16 max_scanline_sprite_span_compact_bytes;
	u8 max_scanline_sprite_span_count;
	u8 max_scanline_sprite_span_patch_bytes;
	u8 costliest_scanline;
	u8 busiest_span_scanline;
	u8 busiest_compact_span_scanline;
} JoustVideoMode3LikeStats;

void JoustVideoMode3Like_Init(void);
void JoustVideoMode3Like_BuildFrame(void);
void JoustVideoMode3Like_PresentFrame(void);
void JoustVideoMode3Like_BuildAndPresent(void);
const u8 *JoustVideoMode3Like_GetTileVram(void);
const JoustUzeboxSprite *JoustVideoMode3Like_GetSprites(void);
u8 JoustVideoMode3Like_GetSpriteCount(void);
const JoustVideoMode3LikeStats *JoustVideoMode3Like_GetStats(void);
const JoustUzeboxFrame *JoustVideoMode3Like_GetBackendFrame(void);

u16 JoustVideoMode3Like_GetGeneratedTileCount(u8 tile_bank);
u8 JoustVideoMode3Like_ReadTilePackedByte(u8 tile_bank, u8 tile, u8 row, u8 byte_col);
u8 JoustVideoMode3Like_ReadTilePixel(u8 tile_bank, u8 tile, u8 x, u8 y);
u8 JoustVideoMode3Like_ReadSpritePixel(const JoustUzeboxSprite *sprite, u8 x, u8 y);
u8 JoustVideoMode3Like_ReadBackgroundPixel(u8 x, u8 y);
void JoustVideoMode3Like_RebuildScanlineLists(void);
const JoustVideoMode3LikeScanlineSprites *JoustVideoMode3Like_GetScanlineSprites(u8 scanline);
u8 JoustVideoMode3Like_BuildScanlineSpriteRows(u8 scanline, JoustVideoMode3LikeScanlineSpriteRow *out_rows, u8 max_rows);
u8 JoustVideoMode3Like_BuildScanlineSpriteSpan(const JoustVideoMode3LikeScanlineSpriteRow *row, JoustVideoMode3LikeScanlineSpriteSpan *out_span);
u8 JoustVideoMode3Like_WriteCompactSpriteSpan(const JoustVideoMode3LikeScanlineSpriteSpan *span, u8 *out_bytes, u8 max_bytes);
u8 JoustVideoMode3Like_ReadCompactSpriteSpan(const u8 *bytes, u8 byte_count, JoustVideoMode3LikeScanlineSpriteSpan *out_span);
u8 JoustVideoMode3Like_ApplyCompactSpriteSpan(const u8 *bytes, u8 byte_count, u8 *out_packed);
void JoustVideoMode3Like_ApplyScanlineSpriteSpan(const JoustVideoMode3LikeScanlineSpriteSpan *span, u8 *out_packed);
u8 JoustVideoMode3Like_BuildScanlineSpriteSpans(u8 scanline, JoustVideoMode3LikeScanlineSpriteSpan *out_spans, u8 max_spans);
const JoustVideoMode3LikeScanlineSpriteSpan *JoustVideoMode3Like_BuildScanlineSpriteSpansToInternalBuffer(u8 scanline);
const JoustVideoMode3LikeScanlineSpriteSpan *JoustVideoMode3Like_GetScanlineSpriteSpanBuffer(void);
u8 JoustVideoMode3Like_GetScanlineSpriteSpanCount(void);
u16 JoustVideoMode3Like_RebuildFrameSpriteSpanCommands(void);
u16 JoustVideoMode3Like_RebuildFrameSpriteSpanByteStream(void);
const JoustVideoMode3LikeScanlineSpriteSpan *JoustVideoMode3Like_GetFrameSpriteSpanBuffer(void);
const u8 *JoustVideoMode3Like_GetFrameSpriteSpanByteStreamBuffer(void);
u16 JoustVideoMode3Like_GetFrameSpriteSpanCount(void);
u16 JoustVideoMode3Like_GetFrameSpriteSpanOverflowCount(void);
u16 JoustVideoMode3Like_GetFrameSpriteSpanByteStreamBytesUsed(void);
u16 JoustVideoMode3Like_GetFrameSpriteSpanByteStreamOverflowCount(void);
const JoustVideoMode3LikeScanlineSpanRange *JoustVideoMode3Like_GetScanlineSpriteSpanRange(u8 scanline);
const JoustVideoMode3LikeScanlineCompactSpanRange *JoustVideoMode3Like_GetScanlineSpriteSpanByteRange(u8 scanline);
const JoustVideoMode3LikeScanlineCompactByteRange *JoustVideoMode3Like_GetScanlineSpriteCompactByteRange(u8 scanline);
const JoustVideoMode3LikeScanlineSpriteRow *JoustVideoMode3Like_BuildScanlineSpriteRowsToInternalBuffer(u8 scanline);
const JoustVideoMode3LikeScanlineSpriteRow *JoustVideoMode3Like_GetScanlineSpriteRowBuffer(void);
u8 JoustVideoMode3Like_GetScanlineSpriteRowCount(void);
void JoustVideoMode3Like_RenderScanline(u8 scanline, u8 *out_pixels);
const u8 *JoustVideoMode3Like_RenderScanlineToInternalBuffer(u8 scanline);
const u8 *JoustVideoMode3Like_GetScanlinePixelBuffer(void);
void JoustVideoMode3Like_PackPixels4bpp(const u8 *pixels, u8 *out_packed);
void JoustVideoMode3Like_RenderScanlinePacked(u8 scanline, u8 *out_packed);
void JoustVideoMode3Like_RenderScanlinePackedFromSpans(u8 scanline, const JoustVideoMode3LikeScanlineSpriteSpan *spans, u8 span_count, u8 *out_packed);
void JoustVideoMode3Like_RenderScanlinePackedFromFrameSpans(u8 scanline, u8 *out_packed);
void JoustVideoMode3Like_RenderScanlinePackedFromCompactBytes(u8 scanline, const u8 *bytes, u16 byte_count, u8 *out_packed);
void JoustVideoMode3Like_RenderScanlinePackedFromCompactSpans(u8 scanline, const u8 *bytes, u16 byte_count, u8 span_count, u8 *out_packed);
void JoustVideoMode3Like_RenderScanlinePackedFromCompactFrameSpans(u8 scanline, u8 *out_packed);
void JoustVideoMode3Like_RenderScanlinePackedDirect(u8 scanline, u8 *out_packed);
const u8 *JoustVideoMode3Like_RenderScanlinePackedDirectToInternalBuffer(u8 scanline);
const u8 *JoustVideoMode3Like_RenderScanlinePackedToInternalBuffer(u8 scanline);
const u8 *JoustVideoMode3Like_GetScanlinePackedBuffer(void);
const u8 *JoustVideoMode3Like_GetDirtyTiles(void);
const JoustVideoMode3LikeDirtyRegion *JoustVideoMode3Like_GetDirtyRegion(void);
u8 JoustVideoMode3Like_IsTileDirty(u8 col, u8 row);
void JoustVideoMode3Like_ClearDirtyTiles(void);
void JoustVideoMode3Like_MarkAllTilesDirty(void);
void JoustVideoMode3Like_MarkTileDirty(u8 col, u8 row);
void JoustVideoMode3Like_RebuildVramUpdateCommands(void);
const JoustVideoMode3LikeVramUpdateCommand *JoustVideoMode3Like_GetVramUpdateCommands(void);
u16 JoustVideoMode3Like_GetVramUpdateCount(void);
u16 JoustVideoMode3Like_GetVramUpdateOverflowCount(void);
void JoustVideoMode3Like_ApplyVramUpdateCommands(u8 *dst_tile_vram, u16 dst_tile_count);
void JoustVideoMode3Like_RebuildCostEstimate(void);
const JoustVideoMode3LikeCostEstimate *JoustVideoMode3Like_GetCostEstimate(void);
const JoustVideoMode3LikeScanlineCost *JoustVideoMode3Like_GetScanlineCost(u8 scanline);

/* Weak hook for the real Uzebox video mode. The current desktop/default stub
 * builds the 160x192, 20x24-tile frame plus 8x8 sprite-cell list. A later
 * custom renderer can override this and draw directly from the linear tile
 * VRAM and sprite cells while fetching pixels through the generated 4bpp banks.
 */
void JoustVideoMode3Like_PlatformPresent(const u8 *tile_vram, const JoustUzeboxSprite *sprites, u8 sprite_count, const JoustVideoMode3LikeStats *stats);

#endif
