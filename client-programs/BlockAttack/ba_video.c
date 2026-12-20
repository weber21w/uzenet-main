#include "ba_video.h"
#include "ba_render.h"
#include "ba_menu.h"
#include "ba_video_fast_table.h"
#include "blockattack_bg_maps.inc"
#include <stdint.h>

/* vram is owned by videoModeBlockAttack.s. */
extern u8 vram[];

BA_VideoState ba_video;

u8 ba_vm_field_start;
u8 ba_vm_field_end;
u8 ba_vm_lines_until_field;
u8 ba_vm_field_lines_left;
u8 ba_vm_fine_y[BA_FIELD_COUNT];
u8 ba_vm_p1_start_lo;
u8 ba_vm_p1_start_hi;
u8 ba_vm_p2_start_lo;
u8 ba_vm_p2_start_hi;
u8 ba_vm_p1_guard_lo;
u8 ba_vm_p1_guard_hi;
u8 ba_vm_p2_guard_lo;
u8 ba_vm_p2_guard_hi;
u8 ba_vm_p1_visible_rows_left;
u8 ba_vm_p2_visible_rows_left;

static u8 ba_ui_start_logical_y[BA_FIELD_COUNT];
static u8 ba_ui_p1_garbage;
static u8 ba_ui_p2_garbage;
static u8 ba_ui_p1_garbage_gray;
static u8 ba_ui_p2_garbage_gray;
static u8 ba_ui_garbage_scan_row;
static u16 ba_ui_p1_garbage_cells;
static u16 ba_ui_p2_garbage_cells;
static u8 ba_ui_p1_garbage_scan_gray;
static u8 ba_ui_p2_garbage_scan_gray;
/* When a complete scan proves both incoming counters are zero, stop touching
 * the 12 staging cells per displayed frame until a delivery serial or queued
 * attack changes.  This is frontend-only state. */
static u16 ba_ui_p1_garbage_serial;
static u16 ba_ui_p2_garbage_serial;
static u8 ba_ui_garbage_scan_active;
static u8 ba_ui_flags;
static u8 ba_ui_finished;
static u8 ba_ui_start_overlay;
static u8 ba_ui_result_banner_key;
static u8 ba_ui_result_prompt_visible;
static u8 ba_ui_pause_key;
/* Packed presentation-only state for the two incoming-attack telegraphs. */
static u8 ba_ui_effect_bits;
static u8 ba_title_selected;
static u8 ba_title_ai_level;
static u8 ba_title_status;
static u8 ba_title_anim_tick;
static u8 BA_VideoGameplayBgTile(u8 tx, u8 ty);
static u8 BA_VideoDigitTile(u8 value);
static u8 ba_gameplay_bg_theme;
static u8 ba_panel_anim_x[BA_FIELD_COUNT];
static u8 ba_panel_anim_y[BA_FIELD_COUNT];
static u8 ba_panel_anim_valid[BA_FIELD_COUNT];
static u8 ba_panel_anim_phase;
static u8 ba_panel_anim_last_tick;
static u8 ba_panel_anim_phase_valid;
static u8 ba_panel_anim_cycle_slot;
static u8 ba_prepared_scroll[BA_FIELD_COUNT];
#if BA_EXPERIMENTAL_SPLIT_SCROLL
static u8 ba_cursor_prev_x[BA_FIELD_COUNT];
static u8 ba_cursor_prev_y[BA_FIELD_COUNT];
static u8 ba_cursor_prev_visible[BA_FIELD_COUNT];
#endif

#define BA_UI_FLAG_P1_GAME_OVER 0x01u
#define BA_UI_FLAG_P2_GAME_OVER 0x02u
#define BA_UI_FLAG_P1_MARKER    0x08u
#define BA_UI_FLAG_P2_MARKER    0x10u

#define BA_UI_EFFECT_P1_TELEGRAPH 0x01u
#define BA_UI_EFFECT_P2_TELEGRAPH 0x02u

static u8 *BA_VramFieldAddr(u8 field, u8 tile_row)
{
	u8 x = (field == BA_FIELD_P2) ? BA_FIELD_P2_TILE_X : BA_FIELD_P1_TILE_X;
	return &vram[((u16)(BA_FIELD_TILE_Y + tile_row) * BA_SCREEN_TILES_W) + x];
}

static void BA_VideoWriteFieldTile(u8 field, u8 x, u8 y, u8 tile)
{
	u16 index;

	if (field >= BA_FIELD_COUNT || x >= BA_FIELD_TILE_COLS || y >= (u8)(BA_FIELD_VISIBLE_TILE_ROWS + BA_FIELD_GUARD_TILE_ROWS)) {
		return;
	}

	if (y < BA_FIELD_VISIBLE_TILE_ROWS) {
		u8 sx = (field == BA_FIELD_P2) ? (u8)(BA_FIELD_P2_TILE_X + x) : (u8)(BA_FIELD_P1_TILE_X + x);
#if BA_STOCK_MODE3
		/* Mode 3 encodes ROM tile IDs in VRAM; always go through SetTile(). */
		SetTile(sx, (u8)(BA_FIELD_TILE_Y + y), tile);
#else
		index = ((u16)(BA_FIELD_TILE_Y + y) * BA_SCREEN_TILES_W) + sx;
		if (vram[index] != tile) {
			vram[index] = tile;
		}
#endif
	}
	else {
		index = ((u16)(y - BA_FIELD_VISIBLE_TILE_ROWS) * BA_FIELD_TILE_COLS) + x;
		if (ba_video.guard[field][index] != tile) {
			ba_video.guard[field][index] = tile;
		}
	}
}

void BA_VideoInit(void)
{
	u8 f;
	u16 i;
	ba_video.field_start = BA_FIELD_START_NORMAL;
	ba_video.field_end = BA_FIELD_START_NORMAL;
	ba_vm_field_start = BA_FIELD_START_NORMAL;
	ba_vm_field_end = BA_FIELD_START_NORMAL;
	ba_vm_lines_until_field = BA_FIELD_START_NORMAL;
	ba_vm_field_lines_left = BA_FIELD_VISIBLE_SCANLINES;
	ba_vm_p1_start_lo = 0u;
	ba_vm_p1_start_hi = 0u;
	ba_vm_p2_start_lo = 0u;
	ba_vm_p2_start_hi = 0u;
	ba_vm_p1_guard_lo = 0u;
	ba_vm_p1_guard_hi = 0u;
	ba_vm_p2_guard_lo = 0u;
	ba_vm_p2_guard_hi = 0u;
	ba_vm_p1_visible_rows_left = 0u;
	ba_vm_p2_visible_rows_left = 0u;
	for (f = 0u; f < BA_FIELD_COUNT; f++) {
#if BA_EXPERIMENTAL_SPLIT_SCROLL
		ba_cursor_prev_x[f] = 0xffu;
		ba_cursor_prev_y[f] = 0xffu;
		ba_cursor_prev_visible[f] = 0u;
#endif
		ba_video.scroll[f] = 0u;
		ba_prepared_scroll[f] = 0xffu;
		ba_video.start_row[f] = 0u;
		ba_video.fine_y[f] = 0u;
		ba_video.visible_rows_left[f] = BA_FIELD_VISIBLE_TILE_ROWS;
		ba_video.start_addr[f] = BA_VramFieldAddr(f, 0u);
		ba_video.guard_start_addr[f] = &ba_video.guard[f][0];
		ba_vm_fine_y[f] = 0u;
		for (i = 0u; i < BA_FIELD_GUARD_SIZE; i++) {
			ba_video.guard[f][i] = BA_TILE_EMPTY;
		}
		for (i = 0u; i < BA_FIELD_LOGICAL_SIZE; i++) {
			ba_video.shadow[f][i] = BA_VIDEO_SHADOW_INVALID;
		}
	}
	ba_ui_start_logical_y[BA_FIELD_P1] = 0xffu;
	ba_ui_start_logical_y[BA_FIELD_P2] = 0xffu;
	ba_ui_p1_garbage = 0xffu;
	ba_ui_p2_garbage = 0xffu;
	ba_ui_p1_garbage_gray = 0xffu;
	ba_ui_p2_garbage_gray = 0xffu;
	ba_ui_garbage_scan_row = BA_VISIBLE_ROWS;
	ba_ui_p1_garbage_cells = 0u;
	ba_ui_p2_garbage_cells = 0u;
	ba_ui_p1_garbage_scan_gray = 0u;
	ba_ui_p2_garbage_scan_gray = 0u;
	ba_ui_p1_garbage_serial = 0xffffu;
	ba_ui_p2_garbage_serial = 0xffffu;
	ba_ui_garbage_scan_active = 1u;
	ba_ui_flags = 0xffu;
	ba_ui_finished = 0xffu;
	ba_ui_start_overlay = 0xffu;
	ba_ui_result_banner_key = 0xffu;
	ba_ui_result_prompt_visible = 0xffu;
	ba_ui_pause_key = 0xffu;
	ba_ui_effect_bits = 0u;
	ba_title_selected = 0xffu;
	ba_title_ai_level = 0xffu;
	ba_title_status = 0xffu;
	ba_title_anim_tick = 0u;
	ba_gameplay_bg_theme = 0u;
	for (f = 0u; f < BA_FIELD_COUNT; f++) {
		ba_panel_anim_x[f] = 0u;
		ba_panel_anim_y[f] = 0u;
		ba_panel_anim_valid[f] = 0u;
	}
	ba_panel_anim_phase = 0u;
	ba_panel_anim_last_tick = 0u;
	ba_panel_anim_phase_valid = 0u;
	ba_panel_anim_cycle_slot = 0u;
	/* Guard buffers never move, so publish their raster addresses once. */
	{
		uintptr_t addr = (uintptr_t)&ba_video.guard[BA_FIELD_P1][0];
		ba_vm_p1_guard_lo = (u8)(addr & 0xffu);
		ba_vm_p1_guard_hi = (u8)((addr >> 8) & 0xffu);
		addr = (uintptr_t)&ba_video.guard[BA_FIELD_P2][0];
		ba_vm_p2_guard_lo = (u8)(addr & 0xffu);
		ba_vm_p2_guard_hi = (u8)((addr >> 8) & 0xffu);
	}
	BA_VideoPrepareFrame();
}

void BA_VideoUseNormalVram(u8 enabled)
{
	BA_VideoSetFieldStart(enabled ? BA_FIELD_START_NORMAL : BA_FIELD_DEFAULT_START);
}

void BA_VideoSetFieldStart(u8 scanline)
{
	/* The timed raster only snapshots these values; it no longer destroys the
	 * prepared counters.  Re-selecting the already-active mode every frontend
	 * frame therefore needs no writes at all. */
	if (ba_video.field_start == scanline) return;
	ba_video.field_start = scanline;
	ba_vm_field_start = scanline;
	if (scanline == BA_FIELD_START_NORMAL) {
		ba_video.field_end = BA_FIELD_START_NORMAL;
		ba_vm_field_end = BA_FIELD_START_NORMAL;
		ba_vm_lines_until_field = BA_FIELD_START_NORMAL;
		ba_vm_field_lines_left = BA_FIELD_VISIBLE_SCANLINES;
	}
	else {
		ba_video.field_end = (u8)(scanline + BA_FIELD_VISIBLE_SCANLINES);
		ba_vm_field_end = ba_video.field_end;
		ba_vm_lines_until_field = scanline;
		ba_vm_field_lines_left = BA_FIELD_VISIBLE_SCANLINES;
	}
}

void BA_VideoSetScroll(u8 field, u8 scroll_px)
{
	if (field < BA_FIELD_COUNT) {
		/*
		 * One logical block is 16 pixels high, so the visible phase is 0..15.
		 * Clamp rather than mask: BA_Game::pixels reaches BA_BSIZE before the
		 * following update commits the new board row.  Masking the scaled value
		 * 16 back to zero made the field visibly jump backward for that interval.
		 */
		ba_video.scroll[field] = (scroll_px > 15u) ? 15u : scroll_px;
	}
}

void BA_VideoSetGameplayBackground(u8 theme)
{
	/* The compact 218-tile bank keeps every background below the Mode 3
	 * RAM-tile offset ceiling, so both renderers can use all eight themes. */
	ba_gameplay_bg_theme = (u8)(theme & (BA_BG_THEME_COUNT - 1u));
}

void BA_VideoSetScrollFromPixels(u8 field, u8 pixels)
{
	u8 scroll_px;
	/*
	 * BA_Game::pixels advances from 0..BA_BSIZE while the stack rises by one
	 * 16-pixel logical block. Exact for the complete 0..50 range, but avoids
	 * both AVR's divide-by-50 helper and a second public-function call.
	 */
	if (field >= BA_FIELD_COUNT) return;
	scroll_px = (u8)(((u16)pixels * 41u) >> 7u);
	ba_video.scroll[field] = (scroll_px > 15u) ? 15u : scroll_px;
}

void BA_VideoApplyGarbageShake(u8 field, u8 shake_frames, u32 tick)
{
#if BA_EXPERIMENTAL_SPLIT_SCROLL
	u8 scroll;
	u8 amplitude;
	u8 positive;
	if (field >= BA_FIELD_COUNT || shake_frames == 0u) return;
	scroll = ba_video.scroll[field];
	/* Large chain garbage gets a visibly heavier two-pixel kick.  The source
	 * window already has guard rows, so this remains a raster-only displacement
	 * and does not mutate gameplay coordinates or trigger any field redraw. */
	amplitude = (shake_frames >= BA_GARBAGE_SHAKE_12_TO_23_FRAMES) ? 2u : 1u;
	positive = (u8)(((tick + field) & 2u) == 0u);
	if (positive) {
		if (scroll <= (u8)(15u - amplitude)) scroll = (u8)(scroll + amplitude);
		else scroll = (u8)(scroll - amplitude);
	}
	else {
		if (scroll >= amplitude) scroll = (u8)(scroll - amplitude);
		else scroll = (u8)(scroll + amplitude);
	}
	ba_video.scroll[field] = scroll;
#else
	(void)field;
	(void)shake_frames;
	(void)tick;
#endif
}

void BA_VideoPrepareFrame(void)
{
	u8 scroll;
	u8 row;
	u8 fine;
	u8 *addr;
	uintptr_t raw;

	/* Scroll is clamped to 0..15, so each field has only two possible source
	 * tile rows.  Most displayed frames reuse the same phase; update only the
	 * field whose phase actually changed.  The two fixed fields are expanded
	 * explicitly so AVR does not pay a loop, field branch, or row*30 multiply. */
	scroll = ba_video.scroll[BA_FIELD_P1];
	if (ba_prepared_scroll[BA_FIELD_P1] != scroll) {
		ba_prepared_scroll[BA_FIELD_P1] = scroll;
		row = (u8)(scroll >> 3u);
		fine = (u8)(scroll & 7u);
		addr = &vram[(BA_FIELD_TILE_Y * BA_SCREEN_TILES_W) + BA_FIELD_P1_TILE_X];
		if (row) addr += BA_SCREEN_TILES_W;
		ba_video.start_row[BA_FIELD_P1] = row;
		ba_video.fine_y[BA_FIELD_P1] = fine;
		ba_video.visible_rows_left[BA_FIELD_P1] = (u8)(BA_FIELD_VISIBLE_TILE_ROWS - row);
		ba_video.start_addr[BA_FIELD_P1] = addr;
		ba_vm_fine_y[BA_FIELD_P1] = fine;
		raw = (uintptr_t)addr;
		ba_vm_p1_start_lo = (u8)(raw & 0xffu);
		ba_vm_p1_start_hi = (u8)((raw >> 8) & 0xffu);
		ba_vm_p1_visible_rows_left = ba_video.visible_rows_left[BA_FIELD_P1];
	}

	scroll = ba_video.scroll[BA_FIELD_P2];
	if (ba_prepared_scroll[BA_FIELD_P2] != scroll) {
		ba_prepared_scroll[BA_FIELD_P2] = scroll;
		row = (u8)(scroll >> 3u);
		fine = (u8)(scroll & 7u);
		addr = &vram[(BA_FIELD_TILE_Y * BA_SCREEN_TILES_W) + BA_FIELD_P2_TILE_X];
		if (row) addr += BA_SCREEN_TILES_W;
		ba_video.start_row[BA_FIELD_P2] = row;
		ba_video.fine_y[BA_FIELD_P2] = fine;
		ba_video.visible_rows_left[BA_FIELD_P2] = (u8)(BA_FIELD_VISIBLE_TILE_ROWS - row);
		ba_video.start_addr[BA_FIELD_P2] = addr;
		ba_vm_fine_y[BA_FIELD_P2] = fine;
		raw = (uintptr_t)addr;
		ba_vm_p2_start_lo = (u8)(raw & 0xffu);
		ba_vm_p2_start_hi = (u8)((raw >> 8) & 0xffu);
		ba_vm_p2_visible_rows_left = ba_video.visible_rows_left[BA_FIELD_P2];
	}
}

#if BA_EXPERIMENTAL_SPLIT_SCROLL
static inline __attribute__((always_inline)) u8 BA_VideoCursorComposite(BA_Cell block, u8 quad)
{
	u8 special;
	quad &= 3u;
	if ((block & BA_CELL_COLOR_MASK) == BA_CELL_SPECIAL_COLOR) {
		special = (u8)((block & BA_CELL_SPECIAL_MASK) >> BA_CELL_SPECIAL_SHIFT);
		if (special == BA_CELL_SPECIAL_GARBAGE) return (u8)(BA_TILE_CURSOR_GARBAGE_BASE + quad);
		if (special == BA_CELL_SPECIAL_GRAY) return (u8)(BA_TILE_CURSOR_GREY_BASE + quad);
		return (u8)(BA_TILE_CURSOR_EMPTY_BASE + quad);
	}
	return (u8)(BA_TILE_CURSOR_BLOCK_BASE +
		((u8)(block & BA_CELL_COLOR_MASK) * BA_BLOCK_VARIANTS) + quad);
}
#endif

static inline __attribute__((always_inline)) u8 BA_VideoNormalGarbageSliceAt(
    const BA_Game *g, BA_Cell block, u8 x, u8 y, u8 quad)
{
    u8 left = (u8)(x == 0u || g->board[x - 1u][y] != block);
    u8 right = (u8)(x + 1u >= BA_PLAY_COLS || g->board[x + 1u][y] != block);
    u8 bottom = (u8)(y == 0u || g->board[x][y - 1u] != block);
    u8 top = (u8)(y + 1u >= BA_ROWS || g->board[x][y + 1u] != block);
    switch (quad & 3u) {
    case BA_BLOCK_QUAD_UL:
        if (top && left) return BA_GARBAGE_TILE(BA_TILE_GARBAGE_BASE, BA_BLOCK_QUAD_UL);
        if (top) return BA_TILE_GARBAGE_EDGE_TOP;
        if (left) return BA_TILE_GARBAGE_EDGE_LEFT;
        break;
    case BA_BLOCK_QUAD_UR:
        if (top && right) return BA_GARBAGE_TILE(BA_TILE_GARBAGE_BASE, BA_BLOCK_QUAD_UR);
        if (top) return BA_TILE_GARBAGE_EDGE_TOP;
        if (right) return BA_TILE_GARBAGE_EDGE_RIGHT;
        break;
    case BA_BLOCK_QUAD_BL:
        if (bottom && left) return BA_GARBAGE_TILE(BA_TILE_GARBAGE_BASE, BA_BLOCK_QUAD_BL);
        if (bottom) return BA_TILE_GARBAGE_EDGE_BOTTOM;
        if (left) return BA_TILE_GARBAGE_EDGE_LEFT;
        break;
    default:
        if (bottom && right) return BA_GARBAGE_TILE(BA_TILE_GARBAGE_BASE, BA_BLOCK_QUAD_BR);
        if (bottom) return BA_TILE_GARBAGE_EDGE_BOTTOM;
        if (right) return BA_TILE_GARBAGE_EDGE_RIGHT;
        break;
    }
    return BA_TILE_GARBAGE_FILL;
}

/* Decode the complete 2x2 appearance locally.  BA_VideoWriteMetaCell() is the
 * only runtime caller that needs all four quadrants, so crossing into
 * ba_render.c used to cost an extra function call plus repeated public packed
 * cell helpers for every dirty panel. */
static inline __attribute__((always_inline)) void BA_VideoCellMetaTiles(
	u8 field, const BA_Game *g, BA_Cell block, u8 x, u8 y, u8 tiles[4])
{
	u8 base;
	u8 special;
	u8 color;
	u16 state_bits;
	u16 timer_bits;

	if ((block & BA_CELL_COLOR_MASK) == BA_CELL_SPECIAL_COLOR) {
		special = (u8)((block & BA_CELL_SPECIAL_MASK) >> BA_CELL_SPECIAL_SHIFT);
		if (special == BA_CELL_SPECIAL_GARBAGE) {
			tiles[0] = BA_VideoNormalGarbageSliceAt(g, block, x, y, 0u);
			tiles[1] = BA_VideoNormalGarbageSliceAt(g, block, x, y, 1u);
			tiles[2] = BA_VideoNormalGarbageSliceAt(g, block, x, y, 2u);
			tiles[3] = BA_VideoNormalGarbageSliceAt(g, block, x, y, 3u);
			goto cursor;
		}
		else if (special == BA_CELL_SPECIAL_GRAY) base = BA_TILE_GREY_GARBAGE_BASE;
		else {
			tiles[0] = BA_TILE_EMPTY;
			tiles[1] = BA_TILE_EMPTY;
			tiles[2] = BA_TILE_EMPTY;
			tiles[3] = BA_TILE_EMPTY;
			goto cursor;
		}
	}
	else {
		color = (u8)(block & BA_CELL_COLOR_MASK);
		state_bits = (u16)(block & BA_CELL_STATE_MASK);
		timer_bits = (u16)(block & BA_CELL_TIMER_MASK);
		if (y == 0u && state_bits == 0u) {
			base = (u8)(BA_TILE_INCOMING_BLOCK_BASE + (color * BA_BLOCK_VARIANTS));
		}
		else if (state_bits == (BA_CELL_STATE_WAITING << BA_CELL_STATE_SHIFT)) {
			base = (timer_bits <= (BA_MATCH_FLASH_STEPS << BA_CELL_TIMER_SHIFT) &&
				(timer_bits & (1u << BA_CELL_TIMER_SHIFT))) ?
				(u8)(BA_TILE_BLOCK_BASE + (color * BA_BLOCK_VARIANTS)) :
				(u8)(BA_TILE_MATCH_BLOCK_BASE + (color * BA_BLOCK_VARIANTS));
		}
		else if (state_bits == (BA_CELL_STATE_HANGING << BA_CELL_STATE_SHIFT) &&
			timer_bits > ((BA_HANGTIME - BA_GARBAGE_REVEAL_FLASH_STEPS) << BA_CELL_TIMER_SHIFT)) {
			base = (u8)(BA_TILE_MATCH_BLOCK_BASE + (color * BA_BLOCK_VARIANTS));
		}
		else if (state_bits == 0u && ba_panel_anim_valid[field] &&
			ba_panel_anim_x[field] == x && ba_panel_anim_y[field] == y) {
			base = (u8)(BA_TILE_ANIM_BLOCK_BASE + (color * BA_BLOCK_VARIANTS));
		}
		else {
			base = (u8)(BA_TILE_BLOCK_BASE + (color * BA_BLOCK_VARIANTS));
		}
	}

	tiles[0] = base;
	tiles[1] = (u8)(base + 1u);
	tiles[2] = (u8)(base + 2u);
	tiles[3] = (u8)(base + 3u);

cursor:
#if BA_EXPERIMENTAL_SPLIT_SCROLL
	/* Cursor composites replace only the two outside corners of its pair. */
	if (!g->game_over && g->cursor_x < (BA_PLAY_COLS - 1u) &&
		g->cursor_y < BA_VISIBLE_ROWS && y == (u8)(g->cursor_y + 1u)) {
		if (x == g->cursor_x) {
			tiles[BA_BLOCK_QUAD_UL] = BA_VideoCursorComposite(block, BA_BLOCK_QUAD_UL);
			tiles[BA_BLOCK_QUAD_BL] = BA_VideoCursorComposite(block, BA_BLOCK_QUAD_BL);
		}
		else if (x == (u8)(g->cursor_x + 1u)) {
			tiles[BA_BLOCK_QUAD_UR] = BA_VideoCursorComposite(block, BA_BLOCK_QUAD_UR);
			tiles[BA_BLOCK_QUAD_BR] = BA_VideoCursorComposite(block, BA_BLOCK_QUAD_BR);
		}
	}
#else
	(void)field;
	(void)g;
#endif
}

static void BA_VideoWriteMetaCell(u8 field, u8 logical_x, u8 logical_y, const BA_Game *g,
	BA_Cell block, u8 board_y)
{
	u8 tx = (u8)(logical_x << 1u);
	u8 ty = (u8)(logical_y << 1u);
	u8 tiles[4];
	BA_VideoCellMetaTiles(field, g, block, logical_x, board_y, tiles);

	/* This function is only called with validated field/cell coordinates.
	 * Write the complete 2x2 metatile through two row pointers instead of
	 * paying the generic bounds/address path four times. */
	if (logical_y < BA_VISIBLE_ROWS) {
#if BA_STOCK_MODE3
		u8 sx = (field == BA_FIELD_P2) ?
			(u8)(BA_FIELD_P2_TILE_X + tx) : (u8)(BA_FIELD_P1_TILE_X + tx);
		u8 sy = (u8)(BA_FIELD_TILE_Y + ty);
		SetTile(sx, sy, tiles[BA_BLOCK_QUAD_UL]);
		SetTile((u8)(sx + 1u), sy, tiles[BA_BLOCK_QUAD_UR]);
		SetTile(sx, (u8)(sy + 1u), tiles[BA_BLOCK_QUAD_BL]);
		SetTile((u8)(sx + 1u), (u8)(sy + 1u), tiles[BA_BLOCK_QUAD_BR]);
#else
		u8 *top = BA_VramFieldAddr(field, ty);
		u8 *bottom = top + BA_SCREEN_TILES_W;
		if (top[tx] != tiles[BA_BLOCK_QUAD_UL]) top[tx] = tiles[BA_BLOCK_QUAD_UL];
		if (top[tx + 1u] != tiles[BA_BLOCK_QUAD_UR]) top[tx + 1u] = tiles[BA_BLOCK_QUAD_UR];
		if (bottom[tx] != tiles[BA_BLOCK_QUAD_BL]) bottom[tx] = tiles[BA_BLOCK_QUAD_BL];
		if (bottom[tx + 1u] != tiles[BA_BLOCK_QUAD_BR]) bottom[tx + 1u] = tiles[BA_BLOCK_QUAD_BR];
#endif
	}
	else {
		u8 *top = &ba_video.guard[field][0];
		u8 *bottom = top + BA_FIELD_TILE_COLS;
		if (top[tx] != tiles[BA_BLOCK_QUAD_UL]) top[tx] = tiles[BA_BLOCK_QUAD_UL];
		if (top[tx + 1u] != tiles[BA_BLOCK_QUAD_UR]) top[tx + 1u] = tiles[BA_BLOCK_QUAD_UR];
		if (bottom[tx] != tiles[BA_BLOCK_QUAD_BL]) bottom[tx] = tiles[BA_BLOCK_QUAD_BL];
		if (bottom[tx + 1u] != tiles[BA_BLOCK_QUAD_BR]) bottom[tx + 1u] = tiles[BA_BLOCK_QUAD_BR];
	}
}

/*
 * Fast steady-state shadow key.  Cursor and idle-animation transitions already
 * invalidate their cells explicitly, so this only needs to represent the
 * underlying board appearance.  Keeping this decoder local avoids the full
 * cursor/animation/render path for all 156 cells on every displayed frame.
 */
static inline __attribute__((always_inline)) u8 BA_VideoCellVisualKeyNormal(BA_Cell block)
{
	u8 color;
	u16 state_bits;
	u16 timer_bits;

	if ((block & BA_CELL_COLOR_MASK) == BA_CELL_SPECIAL_COLOR) {
		u8 special = (u8)((block & BA_CELL_SPECIAL_MASK) >> BA_CELL_SPECIAL_SHIFT);
		if (special == BA_CELL_SPECIAL_GARBAGE) return BA_TILE_GARBAGE_BASE;
		if (special == BA_CELL_SPECIAL_GRAY) return BA_TILE_GREY_GARBAGE_BASE;
		return BA_TILE_EMPTY;
	}

	color = (u8)(block & BA_CELL_COLOR_MASK);
	state_bits = (u16)(block & BA_CELL_STATE_MASK);
	timer_bits = (u16)(block & BA_CELL_TIMER_MASK);
	if (state_bits == (BA_CELL_STATE_WAITING << BA_CELL_STATE_SHIFT)) {
		if (timer_bits <= (BA_MATCH_FLASH_STEPS << BA_CELL_TIMER_SHIFT) &&
				(timer_bits & (1u << BA_CELL_TIMER_SHIFT))) {
			return (u8)(BA_TILE_BLOCK_BASE + (color * BA_BLOCK_VARIANTS));
		}
		return (u8)(BA_TILE_MATCH_BLOCK_BASE + (color * BA_BLOCK_VARIANTS));
	}
	if (state_bits == (BA_CELL_STATE_HANGING << BA_CELL_STATE_SHIFT)) {
		u8 timer = (u8)(timer_bits >> BA_CELL_TIMER_SHIFT);
		/* Timers above BA_HANGTIME are the compact TA-style garbage reveal
		 * stagger. Keep that cell looking like garbage until its own reveal slot. */
		if (timer > BA_HANGTIME) {
			return BA_TILE_GARBAGE_BASE;
		}
		if (timer > (BA_HANGTIME - BA_GARBAGE_REVEAL_FLASH_STEPS)) {
			return (u8)(BA_TILE_MATCH_BLOCK_BASE + (color * BA_BLOCK_VARIANTS));
		}
	}
	return (u8)(BA_TILE_BLOCK_BASE + (color * BA_BLOCK_VARIANTS));
}

static inline __attribute__((always_inline)) u8 BA_VideoCellVisualKeyIncoming(BA_Cell block)
{
	if ((block & BA_CELL_COLOR_MASK) != BA_CELL_SPECIAL_COLOR &&
			(block & BA_CELL_STATE_MASK) == 0u) {
		return (u8)(BA_TILE_INCOMING_BLOCK_BASE +
			((u8)(block & BA_CELL_COLOR_MASK) * BA_BLOCK_VARIANTS));
	}
	return BA_VideoCellVisualKeyNormal(block);
}

void BA_VideoRebuildFieldRow(u8 field, const BA_Game *g, u8 logical_y)
{
	u8 x;
	u8 src_y;

	if (field >= BA_FIELD_COUNT || logical_y >= BA_FIELD_LOGICAL_ROWS) {
		return;
	}

	/*
	 * logical_y is top-to-bottom in the expanded video field.  The gameplay
	 * board is bottom-origin, so invert here in one place.  logical_y 12 writes
	 * to the two guard rows instead of visible vram[].
	 */
	src_y = (u8)((BA_FIELD_LOGICAL_ROWS - 1u) - logical_y);
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		u16 shadow_index = BA_VIDEO_SHADOW_INDEX(x, logical_y);
		BA_Cell block = g->board[x][src_y];
		u8 visual_key = (src_y == 0u) ? BA_VideoCellVisualKeyIncoming(block) : BA_VideoCellVisualKeyNormal(block);
		if (ba_video.shadow[field][shadow_index] == visual_key) {
			continue;
		}
		BA_VideoWriteMetaCell(field, x, logical_y, g, block, src_y);
		ba_video.shadow[field][shadow_index] = visual_key;
	}
}

#if BA_EXPERIMENTAL_SPLIT_SCROLL
static void BA_VideoInvalidateCursorCell(u8 field, u8 x, u8 cursor_y)
{
	u8 logical_y;
	if (field >= BA_FIELD_COUNT || x >= BA_PLAY_COLS || cursor_y >= BA_VISIBLE_ROWS) {
		return;
	}
	logical_y = (u8)((BA_VISIBLE_ROWS - 1u) - cursor_y);
	ba_video.shadow[field][BA_VIDEO_SHADOW_INDEX(x, logical_y)] = BA_VIDEO_SHADOW_INVALID;
}

static void BA_VideoTrackCursor(u8 field, const BA_Game *g)
{
	u8 visible;
	u8 changed;

	visible = (u8)(!g->game_over && g->cursor_x < (BA_PLAY_COLS - 1u) &&
		g->cursor_y < BA_VISIBLE_ROWS);
	changed = (u8)(visible != ba_cursor_prev_visible[field] ||
		(visible && (g->cursor_x != ba_cursor_prev_x[field] ||
			g->cursor_y != ba_cursor_prev_y[field])));
	if (!changed) {
		return;
	}

	if (ba_cursor_prev_visible[field]) {
		BA_VideoInvalidateCursorCell(field, ba_cursor_prev_x[field], ba_cursor_prev_y[field]);
		BA_VideoInvalidateCursorCell(field, (u8)(ba_cursor_prev_x[field] + 1u), ba_cursor_prev_y[field]);
	}
	if (visible) {
		BA_VideoInvalidateCursorCell(field, g->cursor_x, g->cursor_y);
		BA_VideoInvalidateCursorCell(field, (u8)(g->cursor_x + 1u), g->cursor_y);
	}
	ba_cursor_prev_x[field] = g->cursor_x;
	ba_cursor_prev_y[field] = g->cursor_y;
	ba_cursor_prev_visible[field] = visible;
}
#endif

static void BA_VideoRebuildOneField(u8 field, const BA_Game *g)
{
	u8 x;

	if (field >= BA_FIELD_COUNT) {
		return;
	}
#if BA_EXPERIMENTAL_SPLIT_SCROLL
	BA_VideoTrackCursor(field, g);
#endif

	/* BA_Game::board is [column][row], so scan each source column contiguously
	 * instead of bouncing among six 60-byte-separated arrays for every video
	 * row.  The visual shadow is stored column-major too, so both pointers now
	 * advance by one byte/cell with no per-cell multiply/address rebuild. */
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		const BA_Cell *cell = &g->board[x][BA_FIELD_LOGICAL_ROWS - 1u];
		u8 *shadow = &ba_video.shadow[field][BA_VIDEO_SHADOW_INDEX(x, 0u)];
		u8 logical_y = 0u;
		u8 board_y;

		/* Rows 12..1 can never use the dark incoming artwork, so keep that
		 * branch entirely out of the 144-cell common scan. */
		for (board_y = (BA_FIELD_LOGICAL_ROWS - 1u); board_y != 0u; board_y--) {
			BA_Cell block = *cell--;
			u8 visual_key = BA_VideoCellVisualKeyNormal(block);
			if (*shadow != visual_key) {
				BA_VideoWriteMetaCell(field, x, logical_y, g, block, board_y);
				*shadow = visual_key;
			}
			shadow++;
			logical_y++;
		}

		{
			BA_Cell block = *cell; /* board row 0 / guard logical row */
			u8 visual_key = BA_VideoCellVisualKeyIncoming(block);
			if (*shadow != visual_key) {
				BA_VideoWriteMetaCell(field, x, logical_y, g, block, 0u);
				*shadow = visual_key;
			}
		}
	}
}

static u8 BA_VideoFindIdlePanel(const BA_Game *g, u8 field, u8 *out_x, u8 *out_y)
{
    /* Search only 12 candidates in the lower six visible rows.  They are
     * normally populated, so animation stays visible without a full-board scan.
     * cycle_slot advances by 17 modulo 36 once per animation cycle, avoiding a
     * 32-bit ticks/24 divide on every animation start. */
    u8 slot = (u8)(ba_panel_anim_cycle_slot + (field * 7u));
    u8 probe;
    if (slot >= (BA_PLAY_COLS * 6u)) slot = (u8)(slot - (BA_PLAY_COLS * 6u));
    for (probe = 0u; probe < 12u; probe++) {
        u8 packed = pgm_read_byte(&ba_anim_slot_xy_lut[slot]);
        u8 x = (u8)(packed & 7u);
        u8 y = (u8)(1u + (packed >> 3u));
        slot++;
        if (slot >= (BA_PLAY_COLS * 6u)) slot = 0u;
        BA_Cell block = g->board[x][y];
        if (!g->game_over && y == (u8)(g->cursor_y + 1u) &&
                (x == g->cursor_x || x == (u8)(g->cursor_x + 1u))) {
            continue;
        }
        /* A candidate only needs to be a stable basic cell.  One packed mask
         * test replaces garbage + waiting + hanging + falling helper calls. */
        if ((block & BA_CELL_COLOR_MASK) != BA_CELL_SPECIAL_COLOR &&
                (block & BA_CELL_STATE_MASK) == 0u) {
            *out_x = x;
            *out_y = y;
            return 1u;
        }
    }
    return 0u;
}

void BA_VideoUpdatePanelAnimation(const BA_Versus *vs)
{
    u8 phase;
    u8 field;
    u8 tick8;

    if (vs == 0) return;
    tick8 = (u8)vs->p1.ticks;
    if (!ba_panel_anim_phase_valid) {
        /* One modulo at animation startup is harmless; steady-state frames use
         * only an 8-bit increment/subtract phase accumulator. */
        ba_panel_anim_phase = (u8)(vs->p1.ticks % BA_PANEL_IDLE_PERIOD_FRAMES);
        ba_panel_anim_last_tick = tick8;
        ba_panel_anim_phase_valid = 1u;
    }
    else {
        u8 delta = (u8)(tick8 - ba_panel_anim_last_tick);
        if (delta == 0u) return; /* paused/net-stalled frame */
        ba_panel_anim_last_tick = tick8;
        ba_panel_anim_phase = (u8)(ba_panel_anim_phase + delta);
        while (ba_panel_anim_phase >= BA_PANEL_IDLE_PERIOD_FRAMES) {
            ba_panel_anim_phase = (u8)(ba_panel_anim_phase - BA_PANEL_IDLE_PERIOD_FRAMES);
        }
    }
    phase = ba_panel_anim_phase;
    if (phase != 0u && phase != BA_PANEL_IDLE_ACTIVE_FRAMES) return;

    for (field = 0u; field < BA_FIELD_COUNT; field++) {
        const BA_Game *g = (field == BA_FIELD_P1) ? &vs->p1 : &vs->p2;
        if (phase == 0u) {
            u8 x;
            u8 y;
            if (BA_VideoFindIdlePanel(g, field, &x, &y)) {
                u8 logical_y = (u8)((BA_FIELD_LOGICAL_ROWS - 1u) - y);
                ba_panel_anim_x[field] = x;
                ba_panel_anim_y[field] = y;
                ba_panel_anim_valid[field] = 1u;
                BA_RenderSetIdleAnimCell(field, g, x, y, 1u);
                ba_video.shadow[field][BA_VIDEO_SHADOW_INDEX(x, logical_y)] = BA_VIDEO_SHADOW_INVALID;
            }
            else {
                ba_panel_anim_valid[field] = 0u;
                BA_RenderSetIdleAnimCell(field, g, 0u, 0u, 0u);
            }
        }
        else if (ba_panel_anim_valid[field]) {
            u8 x = ba_panel_anim_x[field];
            u8 y = ba_panel_anim_y[field];
            u8 logical_y = (u8)((BA_FIELD_LOGICAL_ROWS - 1u) - y);
            BA_RenderSetIdleAnimCell(field, g, x, y, 0u);
            ba_video.shadow[field][BA_VIDEO_SHADOW_INDEX(x, logical_y)] = BA_VIDEO_SHADOW_INVALID;
            ba_panel_anim_valid[field] = 0u;
        }
    }
    if (phase == 0u) {
        ba_panel_anim_cycle_slot = (u8)(ba_panel_anim_cycle_slot + 17u);
        if (ba_panel_anim_cycle_slot >= (BA_PLAY_COLS * 6u)) {
            ba_panel_anim_cycle_slot = (u8)(ba_panel_anim_cycle_slot - (BA_PLAY_COLS * 6u));
        }
    }
}

void BA_VideoRebuildFields(const BA_Versus *vs)
{
	BA_VideoRebuildOneField(BA_FIELD_P1, &vs->p1);
	BA_VideoRebuildOneField(BA_FIELD_P2, &vs->p2);
}

void BA_VideoInvalidateAllFields(void)
{
	u8 field;
	u8 i;
	for (field = 0u; field < BA_FIELD_COUNT; field++) {
		for (i = 0u; i < BA_FIELD_LOGICAL_SIZE; i++) {
			ba_video.shadow[field][i] = BA_VIDEO_SHADOW_INVALID;
		}
	}
}

static u8 BA_VideoScreenTileToField(u8 tx, u8 *field, u8 *local_x)
{
	if (tx >= BA_FIELD_P1_TILE_X && tx < (u8)(BA_FIELD_P1_TILE_X + BA_FIELD_TILE_COLS)) {
		*field = BA_FIELD_P1;
		*local_x = (u8)(tx - BA_FIELD_P1_TILE_X);
		return 1u;
	}
	if (tx >= BA_FIELD_P2_TILE_X && tx < (u8)(BA_FIELD_P2_TILE_X + BA_FIELD_TILE_COLS)) {
		*field = BA_FIELD_P2;
		*local_x = (u8)(tx - BA_FIELD_P2_TILE_X);
		return 1u;
	}
	return 0u;
}

void BA_VideoInvalidateScreenTile(u8 tx, u8 ty)
{
	u8 field;
	u8 local_x;
	u8 source_y;
	u8 logical_y;

	if (ty < BA_FIELD_TILE_Y || ty >= (u8)(BA_FIELD_TILE_Y + BA_FIELD_TILE_H)) {
		return;
	}
	if (!BA_VideoScreenTileToField(tx, &field, &local_x)) {
		return;
	}

	if (ba_video.field_start == BA_FIELD_START_NORMAL) {
		source_y = (u8)(ty - BA_FIELD_TILE_Y);
	}
	else {
		source_y = (u8)((((u16)(ty - BA_FIELD_TILE_Y) * 8u) + ba_video.scroll[field]) >> 3);
	}
	logical_y = (u8)(source_y >> 1u);
	local_x >>= 1u;
	if (local_x < BA_PLAY_COLS && logical_y < BA_FIELD_LOGICAL_ROWS) {
		ba_video.shadow[field][BA_VIDEO_SHADOW_INDEX(local_x, logical_y)] = BA_VIDEO_SHADOW_INVALID;
	}
}

void BA_VideoSetScreenTile(u8 tx, u8 ty, u8 tile)
{
	u8 source_y;
	u8 field;
	u8 local_x;

	if (tx >= BA_SCREEN_TILES_W || ty >= BA_SCREEN_TILES_H) {
		return;
	}

	if (ba_video.field_start == BA_FIELD_START_NORMAL || ty < BA_FIELD_TILE_Y || ty >= (u8)(BA_FIELD_TILE_Y + BA_FIELD_TILE_H)) {
		SetTile(tx, ty, tile);
		return;
	}

	if (BA_VideoScreenTileToField(tx, &field, &local_x)) {
		source_y = (u8)((((u16)(ty - BA_FIELD_TILE_Y) * 8u) + ba_video.scroll[field]) >> 3);
		BA_VideoWriteFieldTile(field, local_x, source_y, tile);
		return;
	}

	SetTile(tx, ty, tile);
}


#define BA_VIDEO_FIELD_KEY_FLAG 0x8000u
#define BA_VIDEO_FIELD_KEY_FIELD 0x4000u
/* Screen-space particle keys use five bits each for x/y.  The old linear
 * y*30+x key required AVR software divide/modulo by 30 during every particle
 * restore.  30x26 fits naturally in this packed representation. */
#define BA_VIDEO_SCREEN_KEY_X_MASK 0x001fu
#define BA_VIDEO_SCREEN_KEY_Y_SHIFT 5u

static inline __attribute__((always_inline)) u16 BA_VideoEncodeScreenDrawKey(u8 tx, u8 ty)
{
	return (u16)(((u16)ty << BA_VIDEO_SCREEN_KEY_Y_SHIFT) | tx);
}

static inline __attribute__((always_inline)) u8 BA_VideoDecodeScreenDrawKey(u16 key, u8 *tx, u8 *ty)
{
	u8 x;
	u8 y;
	if ((key & BA_VIDEO_FIELD_KEY_FLAG) != 0u) return 0u;
	x = (u8)(key & BA_VIDEO_SCREEN_KEY_X_MASK);
	y = (u8)(key >> BA_VIDEO_SCREEN_KEY_Y_SHIFT);
	if (x >= BA_SCREEN_TILES_W || y >= BA_SCREEN_TILES_H) return 0u;
	*tx = x;
	*ty = y;
	return 1u;
}

static u16 BA_VideoEncodeFieldDrawKey(u8 field, u8 local_x, u8 source_y)
{
	return (u16)(BA_VIDEO_FIELD_KEY_FLAG |
		((field == BA_FIELD_P2) ? BA_VIDEO_FIELD_KEY_FIELD : 0u) |
		((u16)(source_y & 0x1fu) << 4u) | (local_x & 0x0fu));
}

static u8 BA_VideoDecodeFieldDrawKey(u16 key, u8 *field, u8 *local_x, u8 *source_y)
{
	if ((key & BA_VIDEO_FIELD_KEY_FLAG) == 0u) {
		return 0u;
	}
	*field = (key & BA_VIDEO_FIELD_KEY_FIELD) ? BA_FIELD_P2 : BA_FIELD_P1;
	*source_y = (u8)((key >> 4u) & 0x1fu);
	*local_x = (u8)(key & 0x0fu);
	return 1u;
}

u16 BA_VideoParticleDrawKeyQ4(s16 x_q4, s16 y_q4, s16 vy_q4)
{
	s16 px = (s16)(x_q4 >> 4);
	s16 py = (s16)(y_q4 >> 4);
	u8 tx;
	u8 ty;
	u8 field;
	u8 local_x;
	u8 source_y;
	u8 bias;
	u16 rel_px;

	if (px < 0 || py < 0 || px >= (s16)(BA_SCREEN_TILES_W * 8u) ||
			py >= (s16)(BA_SCREEN_TILES_H * 8u)) {
		return BA_VIDEO_DRAW_KEY_INVALID;
	}

	tx = (u8)((u16)px >> 3);
	ty = (u8)((u16)py >> 3);
	if (ba_video.field_start == BA_FIELD_START_NORMAL ||
			py < (s16)ba_video.field_start ||
			py >= (s16)(ba_video.field_start + BA_FIELD_VISIBLE_SCANLINES)) {
		return BA_VideoEncodeScreenDrawKey(tx, ty);
	}

	if (!BA_VideoScreenTileToField(tx, &field, &local_x)) {
		return BA_VideoEncodeScreenDrawKey(tx, ty);
	}

	/* Match the nearest-source-row policy used by the old split prototype. */
	bias = (vy_q4 < 0) ? 3u : 4u;
	rel_px = (u16)((u16)py - ba_video.field_start);
	source_y = (u8)((rel_px + ba_video.scroll[field] + bias) >> 3);
	if (source_y >= (u8)(BA_FIELD_VISIBLE_TILE_ROWS + BA_FIELD_GUARD_TILE_ROWS)) {
		return BA_VIDEO_DRAW_KEY_INVALID;
	}
	return BA_VideoEncodeFieldDrawKey(field, local_x, source_y);
}

u16 BA_VideoSetParticleTileQ4(s16 x_q4, s16 y_q4, s16 vy_q4, u8 tile)
{
	u16 key = BA_VideoParticleDrawKeyQ4(x_q4, y_q4, vy_q4);
	u8 field;
	u8 local_x;
	u8 source_y;

	if (key == BA_VIDEO_DRAW_KEY_INVALID) {
		return key;
	}
	if (BA_VideoDecodeFieldDrawKey(key, &field, &local_x, &source_y)) {
		BA_VideoWriteFieldTile(field, local_x, source_y, tile);
	}
	else {
		u8 tx;
		u8 ty;
		if (BA_VideoDecodeScreenDrawKey(key, &tx, &ty)) {
			SetTile(tx, ty, tile);
		}
	}
	return key;
}

void BA_VideoInvalidateParticleDrawKey(u16 draw_key)
{
	u8 field;
	u8 local_x;
	u8 source_y;

	if (draw_key == BA_VIDEO_DRAW_KEY_INVALID) {
		return;
	}
	if (BA_VideoDecodeFieldDrawKey(draw_key, &field, &local_x, &source_y)) {
		u8 logical_y = (u8)(source_y >> 1u);
		u8 cell_x = (u8)(local_x >> 1u);
		if (cell_x < BA_PLAY_COLS && logical_y < BA_FIELD_LOGICAL_ROWS) {
			ba_video.shadow[field][BA_VIDEO_SHADOW_INDEX(cell_x, logical_y)] = BA_VIDEO_SHADOW_INVALID;
		}
	}
	else {
		u8 tx;
		u8 ty;
		if (BA_VideoDecodeScreenDrawKey(draw_key, &tx, &ty)) {
			BA_VideoInvalidateScreenTile(tx, ty);
		}
	}
}

void BA_VideoRestoreParticleTile(const BA_Versus *vs, u16 draw_key)
{
	u8 field;
	u8 local_x;
	u8 source_y;
	u8 local_y;
	u8 cell_x;
	u8 logical_y;
	u8 board_y;
	u8 quad;
	const BA_Game *g;

	if (vs == 0 || draw_key == BA_VIDEO_DRAW_KEY_INVALID) {
		return;
	}

	if (BA_VideoDecodeFieldDrawKey(draw_key, &field, &local_x, &source_y)) {
		logical_y = (u8)(source_y >> 1u);
		cell_x = (u8)(local_x >> 1u);
		if (cell_x >= BA_PLAY_COLS || logical_y >= BA_FIELD_LOGICAL_ROWS) {
			return;
		}
		g = (field == BA_FIELD_P2) ? &vs->p2 : &vs->p1;
		board_y = (u8)((BA_FIELD_LOGICAL_ROWS - 1u) - logical_y);
		quad = (u8)(((source_y & 1u) << 1u) | (local_x & 1u));
		BA_VideoWriteFieldTile(field, local_x, source_y,
			BA_RenderCellQuadTileAt(g, cell_x, board_y, quad));
		return;
	}

	{
		u8 tx;
		u8 ty;
		if (!BA_VideoDecodeScreenDrawKey(draw_key, &tx, &ty)) {
			return;
		}
		if (ty < BA_FIELD_TILE_Y || ty >= (u8)(BA_FIELD_TILE_Y + BA_FIELD_TILE_H)) {
			return;
		}
		if (!BA_VideoScreenTileToField(tx, &field, &local_x)) {
			/* Outside a well the one-time stage background is the underlay. */
			SetTile(tx, ty, BA_VideoGameplayBgTile(tx, ty));
			return;
		}
		g = (field == BA_FIELD_P2) ? &vs->p2 : &vs->p1;
		local_y = (u8)(ty - BA_FIELD_TILE_Y);
		cell_x = (u8)(local_x >> 1u);
		logical_y = (u8)(local_y >> 1u);
		if (cell_x >= BA_PLAY_COLS || logical_y >= BA_VISIBLE_ROWS) {
			return;
		}
		board_y = (u8)((BA_FIELD_LOGICAL_ROWS - 1u) - logical_y);
		quad = (u8)(((local_y & 1u) << 1u) | (local_x & 1u));
		SetTile(tx, ty, BA_RenderCellQuadTileAt(g, cell_x, board_y, quad));
	}
}


static u8 BA_VideoGameplayBgTile(u8 tx, u8 ty)
{
	u8 map_index;
	u8 col;
	u8 local_tile;
	u8 base;

	/* The Amoebax source art has two opaque wells with only the outer gutters,
	 * center pillar and frame visible. Block Attack adds a second HUD row above
	 * its wells, so the generated map stores 60 top-row entries followed by
	 * 24 rows * 6 visible gutter/center entries = 204 bytes per theme. */
	if (ty < 2u) {
		map_index = (u8)(ty * BA_SCREEN_TILES_W + tx);
	}
	else {
		switch (tx) {
		case 0u:  col = 0u; break;
		case 13u: col = 1u; break;
		case 14u: col = 2u; break;
		case 15u: col = 3u; break;
		case 16u: col = 4u; break;
		case 29u: col = 5u; break;
		default:
			/* Well interiors are immediately covered by gameplay tiles. Keep a
			 * deterministic fallback for the one-time full-screen paint. */
			return BA_BG_TILE(ba_gameplay_bg_theme, (u8)((tx ^ ty) & 3u));
		}
		map_index = (u8)(60u + ((ty - 2u) * 6u) + col);
	}
	if (pgm_read_byte(&ba_amoebax_bg_black[ba_gameplay_bg_theme & 7u][map_index >> 3u]) &
		(u8)(1u << (map_index & 7u))) {
		return BA_TILE_EMPTY;
	}
	base = pgm_read_byte(&ba_amoebax_bg_theme_base[ba_gameplay_bg_theme & 7u]);
	local_tile = pgm_read_byte(&ba_amoebax_bg_map[ba_gameplay_bg_theme & 7u][map_index >> 2u]);
	local_tile = (u8)((local_tile >> ((map_index & 3u) << 1u)) & 3u);
	return (u8)(base + local_tile);
}

void BA_VideoDrawCenterStatus(const BA_Versus *vs)
{
	u8 flags = 0u;
	u8 changed;
	u8 marker_y = (u8)(BA_FIELD_TILE_Y + 1u);

	if (vs == 0) {
		return;
	}

	if (vs->p1.chain > 1u || vs->p1.combo > 3u) flags |= BA_UI_FLAG_P1_MARKER;
	if (vs->p2.chain > 1u || vs->p2.combo > 3u) flags |= BA_UI_FLAG_P2_MARKER;
	if (vs->p1.game_over) flags |= BA_UI_FLAG_P1_GAME_OVER;
	if (vs->p2.game_over) flags |= BA_UI_FLAG_P2_GAME_OVER;
	changed = (u8)(flags ^ ba_ui_flags);

	if (changed & BA_UI_FLAG_P1_MARKER) {
		{
			u8 sx = (u8)(BA_FIELD_CENTER_GAP_X + 1u);
			SetTile(sx, marker_y, (flags & BA_UI_FLAG_P1_MARKER) ?
				BA_TILE_WAIT : BA_VideoGameplayBgTile(sx, marker_y));
		}
	}
	if (changed & BA_UI_FLAG_P2_MARKER) {
		{
			u8 sx = (u8)(BA_FIELD_CENTER_GAP_X + 2u);
			SetTile(sx, marker_y, (flags & BA_UI_FLAG_P2_MARKER) ?
				BA_TILE_WAIT : BA_VideoGameplayBgTile(sx, marker_y));
		}
	}
	ba_ui_flags = flags;
}

static u8 BA_VideoCounterDigitTile(u8 digit)
{
	switch (digit) {
	case 0u: return BA_TILE_GLYPH_0;
	case 1u: return BA_TILE_GLYPH_1;
	case 2u: return BA_TILE_GLYPH_2;
	case 3u: return BA_TILE_GLYPH_3;
	case 4u: return BA_TILE_GLYPH_4;
	case 5u: return BA_TILE_GLYPH_5;
	case 6u: return BA_TILE_GLYPH_6;
	case 7u: return BA_TILE_GLYPH_7;
	case 8u: return BA_TILE_GLYPH_8;
	default: return BA_TILE_GLYPH_9;
	}
}

static void BA_VideoDrawGarbageCounter(u8 field, u8 rows, u8 has_gray,
		u8 old_rows, u8 old_gray)
{
	u8 tens = 0u;
	u8 ones;
	u8 icon = has_gray ? BA_TILE_GREY_GARBAGE_COUNTER : BA_TILE_GARBAGE_COUNTER;

	if (rows > 99u) rows = 99u;
	while (rows >= 10u) {
		rows = (u8)(rows - 10u);
		tens++;
	}
	ones = rows;

	/* The three spacer cells on each side are permanent stage background and
	 * never need to be rewritten when the count changes.  Update the icon only
	 * when gray/non-gray changes and the digits only when the numeric value
	 * changes.  The 0xff startup caches force the first three required writes. */
	if (field == BA_FIELD_P1) {
		if (old_gray != has_gray) SetTile(1u, 1u, icon);
		if (old_rows != (u8)(tens * 10u + ones)) {
			SetTile(2u, 1u, tens ? BA_VideoCounterDigitTile(tens) : BA_VideoGameplayBgTile(2u, 1u));
			SetTile(3u, 1u, BA_VideoCounterDigitTile(ones));
		}
	}
	else {
		if (old_rows != (u8)(tens * 10u + ones)) {
			SetTile(26u, 1u, tens ? BA_VideoCounterDigitTile(tens) : BA_VideoGameplayBgTile(26u, 1u));
			SetTile(27u, 1u, BA_VideoCounterDigitTile(ones));
		}
		if (old_gray != has_gray) SetTile(28u, 1u, icon);
	}
}

static inline u8 BA_VideoCellGarbage(BA_Cell block)
{
	u8 special;
	if ((block & BA_CELL_COLOR_MASK) != BA_CELL_SPECIAL_COLOR) return 0u;
	special = (u8)((block & BA_CELL_SPECIAL_MASK) >> BA_CELL_SPECIAL_SHIFT);
	if (special == BA_CELL_SPECIAL_GARBAGE) return BA_GARBAGE_NORMAL;
	if (special == BA_CELL_SPECIAL_GRAY) return BA_GARBAGE_GRAY;
	return 0u;
}

#if BA_ROOM
static const BA_Async *ba_ui_network;
void BA_VideoSetNetwork(const BA_Async *play) { ba_ui_network=play; }
static u8 BA_VideoHasReady(u8 player) { return ba_ui_network && ba_ui_network->attack_count[player]; }
static u16 BA_VideoReadyCells(u8 player, u8 *gray) {
    u16 cells=0;
    if(ba_ui_network) for(u8 i=0;i<ba_ui_network->attack_count[player];i++) {
        u8 v=ba_ui_network->attacks[player][(ba_ui_network->attack_head[player]+i)&(BA_ASYNC_ATTACKS-1u)];
        if(v&0x80u) { *gray=1;cells+=6; } else cells+=(v&7u)*(v>>3);
    }
    return cells;
}
#else
#define BA_VideoHasReady(player) 0
#define BA_VideoReadyCells(player,gray) 0
#endif

static u16 BA_VideoAddQueuedGarbageCells(const BA_Game *source, u16 cells, u8 *has_gray)
{
	u8 i;
	for (i = 0u; i < source->send_count; i++) {
		const BA_Garbage *item = &source->send_queue[i];
		u16 add;
		if (BA_GarbageIsGrey(item)) {
			add = BA_PLAY_COLS;
			*has_gray = 1u;
		}
		else {
			add = (u16)item->width * item->height;
		}
		/* 99 six-cell row equivalents is all the HUD can display. */
		if (cells >= 594u || add >= (u16)(594u - cells)) {
			return 594u;
		}
		cells = (u16)(cells + add);
	}
	return cells;
}

static void BA_VideoUpdateGarbageCounters(const BA_Versus *vs)
{
	u8 x;
	u8 y;

	/* Once a complete scan has established that there is no staged or queued
	 * incoming garbage, there is nothing useful to rescan.  A newly accepted
	 * garbage object increments next_garbage_number; an attack blocked on the
	 * sender is visible through send_count.  Either condition wakes the scan on
	 * the very next displayed frame. */
	if (!ba_ui_garbage_scan_active) {
		if (vs->p1.next_garbage_number == ba_ui_p1_garbage_serial &&
				vs->p2.next_garbage_number == ba_ui_p2_garbage_serial &&
				vs->p1.send_count == 0u && vs->p2.send_count == 0u &&
                !BA_VideoHasReady(0) && !BA_VideoHasReady(1)) {
			return;
		}
		ba_ui_garbage_scan_active = 1u;
		ba_ui_garbage_scan_row = BA_VISIBLE_ROWS;
		ba_ui_p1_garbage_cells = 0u;
		ba_ui_p2_garbage_cells = 0u;
		ba_ui_p1_garbage_scan_gray = 0u;
		ba_ui_p2_garbage_scan_gray = 0u;
	}
	y = ba_ui_garbage_scan_row;

	/*
	 * Scan just one six-cell staging row per displayed frame.  Incoming garbage
	 * is stored at rows BA_VISIBLE_ROWS..BA_ROWS-2 before it falls into the
	 * normal field.  This keeps the HUD's average cost tiny and, unlike the old
	 * chain meter, reports actual attack pressure.  Row BA_ROWS-1 is the empty
	 * sentinel and is intentionally excluded.
	 */
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		u8 g1 = BA_VideoCellGarbage(vs->p1.board[x][y]);
		u8 g2 = BA_VideoCellGarbage(vs->p2.board[x][y]);
		if (g1 != 0u) {
			if (ba_ui_p1_garbage_cells < 594u) ba_ui_p1_garbage_cells++;
			if (g1 == BA_GARBAGE_GRAY) ba_ui_p1_garbage_scan_gray = 1u;
		}
		if (g2 != 0u) {
			if (ba_ui_p2_garbage_cells < 594u) ba_ui_p2_garbage_cells++;
			if (g2 == BA_GARBAGE_GRAY) ba_ui_p2_garbage_scan_gray = 1u;
		}
	}

	if (y < (u8)(BA_ROWS - 2u)) {
		ba_ui_garbage_scan_row++;
		return;
	}

	/* A blocked suffix is still owned by the sender, so add the opponent's
	 * undelivered queue to this field's incoming total. */
	ba_ui_p1_garbage_cells += BA_VideoReadyCells(0, &ba_ui_p1_garbage_scan_gray);
	ba_ui_p2_garbage_cells += BA_VideoReadyCells(1, &ba_ui_p2_garbage_scan_gray);
	ba_ui_p1_garbage_cells = BA_VideoAddQueuedGarbageCells(&vs->p2,
		ba_ui_p1_garbage_cells, &ba_ui_p1_garbage_scan_gray);
	ba_ui_p2_garbage_cells = BA_VideoAddQueuedGarbageCells(&vs->p1,
		ba_ui_p2_garbage_cells, &ba_ui_p2_garbage_scan_gray);

	{
		u8 p1_rows = (u8)((ba_ui_p1_garbage_cells + (BA_PLAY_COLS - 1u)) / BA_PLAY_COLS);
		u8 p2_rows = (u8)((ba_ui_p2_garbage_cells + (BA_PLAY_COLS - 1u)) / BA_PLAY_COLS);
		if (p1_rows > 99u) p1_rows = 99u;
		if (p2_rows > 99u) p2_rows = 99u;

		if (p1_rows != ba_ui_p1_garbage || ba_ui_p1_garbage_scan_gray != ba_ui_p1_garbage_gray) {
			BA_VideoDrawGarbageCounter(BA_FIELD_P1, p1_rows, ba_ui_p1_garbage_scan_gray,
				ba_ui_p1_garbage, ba_ui_p1_garbage_gray);
			ba_ui_p1_garbage = p1_rows;
			ba_ui_p1_garbage_gray = ba_ui_p1_garbage_scan_gray;
		}
		if (p2_rows != ba_ui_p2_garbage || ba_ui_p2_garbage_scan_gray != ba_ui_p2_garbage_gray) {
			BA_VideoDrawGarbageCounter(BA_FIELD_P2, p2_rows, ba_ui_p2_garbage_scan_gray,
				ba_ui_p2_garbage, ba_ui_p2_garbage_gray);
			ba_ui_p2_garbage = p2_rows;
			ba_ui_p2_garbage_gray = ba_ui_p2_garbage_scan_gray;
		}
	}

	ba_ui_p1_garbage_serial = vs->p1.next_garbage_number;
	ba_ui_p2_garbage_serial = vs->p2.next_garbage_number;
	/* p1_rows/p2_rows include both staged cells and the sender queues.  If both
	 * are zero, the cached serials make it safe to sleep until a new attack. */
	if (ba_ui_p1_garbage == 0u && ba_ui_p2_garbage == 0u &&
			vs->p1.send_count == 0u && vs->p2.send_count == 0u &&
                !BA_VideoHasReady(0) && !BA_VideoHasReady(1)) {
		ba_ui_garbage_scan_active = 0u;
	}
	ba_ui_garbage_scan_row = BA_VISIBLE_ROWS;
	ba_ui_p1_garbage_cells = 0u;
	ba_ui_p2_garbage_cells = 0u;
	ba_ui_p1_garbage_scan_gray = 0u;
	ba_ui_p2_garbage_scan_gray = 0u;
}

static u8 BA_VideoTelegraphWait(const BA_Game *source, u32 tick)
{
	u8 delay;
	u8 shift;
	if (source->send_count == 0u) return 0u;
	delay = BA_GarbageGetDelay(&source->send_queue[0]);
	/* Packed delay thresholds correspond approximately to 45f attack, 45f
	 * telegraph, and 60f final-drop phases. Blink accelerates as impact nears. */
	if (delay > 87u) shift = 4u;
	else if (delay > 49u) shift = 3u;
	else shift = 2u;
	return (u8)(((tick >> shift) & 1u) != 0u);
}

static void BA_VideoDrawIncomingTelegraph(u8 field, const BA_Game *source,
		const BA_Game *target, u8 has_gray, u8 effect_bit)
{
	u8 x = (field == BA_FIELD_P1) ? 1u : 28u;
	u8 normal = has_gray ? BA_TILE_GREY_GARBAGE_COUNTER : BA_TILE_GARBAGE_COUNTER;
	if (source->send_count != 0u || BA_VideoHasReady(field == BA_FIELD_P2)) {
        u8 blink=BA_VideoHasReady(field == BA_FIELD_P2) ? ((target->ticks >> 2)&1u) : BA_VideoTelegraphWait(source,target->ticks);
		SetTile(x, 1u, blink ? BA_TILE_WAIT : normal);
		ba_ui_effect_bits |= effect_bit;
	}
	else if (ba_ui_effect_bits & effect_bit) {
		SetTile(x, 1u, normal);
		ba_ui_effect_bits &= (u8)~effect_bit;
	}
}

void BA_VideoDrawTopStatus(const BA_Versus *vs)
{
	if (vs == 0) {
		return;
	}

	/* Draw an immediate zero before the first incremental scan completes. */
	if (ba_ui_p1_garbage == 0xffu) {
		BA_VideoDrawGarbageCounter(BA_FIELD_P1, 0u, 0u,
			ba_ui_p1_garbage, ba_ui_p1_garbage_gray);
		ba_ui_p1_garbage = 0u;
		ba_ui_p1_garbage_gray = 0u;
	}
	if (ba_ui_p2_garbage == 0xffu) {
		BA_VideoDrawGarbageCounter(BA_FIELD_P2, 0u, 0u,
			ba_ui_p2_garbage, ba_ui_p2_garbage_gray);
		ba_ui_p2_garbage = 0u;
		ba_ui_p2_garbage_gray = 0u;
	}
	if (!vs->finished) {
		BA_VideoUpdateGarbageCounters(vs);
		BA_VideoDrawIncomingTelegraph(BA_FIELD_P1, &vs->p2, &vs->p1,
			(ba_ui_p1_garbage_gray == 1u), BA_UI_EFFECT_P1_TELEGRAPH);
		BA_VideoDrawIncomingTelegraph(BA_FIELD_P2, &vs->p1, &vs->p2,
			(ba_ui_p2_garbage_gray == 1u), BA_UI_EFFECT_P2_TELEGRAPH);
	}

	{
		u8 old_game_flags = ba_ui_flags;
		u8 p1_flag = vs->p1.game_over ? BA_UI_FLAG_P1_GAME_OVER : 0u;
		u8 p2_flag = vs->p2.game_over ? BA_UI_FLAG_P2_GAME_OVER : 0u;
		if ((old_game_flags & BA_UI_FLAG_P1_GAME_OVER) != p1_flag) {
			SetTile(12u, 1u, p1_flag ? BA_TILE_FRAME : BA_VideoGameplayBgTile(12u, 1u));
		}
		if ((old_game_flags & BA_UI_FLAG_P2_GAME_OVER) != p2_flag) {
			SetTile(17u, 1u, p2_flag ? BA_TILE_FRAME : BA_VideoGameplayBgTile(17u, 1u));
		}
		if (ba_ui_finished != vs->finished) {
			SetTile(14u, 0u, vs->finished ? BA_TILE_FRAME : BA_VideoGameplayBgTile(14u, 0u));
			SetTile(15u, 0u, vs->finished ? BA_TILE_FRAME : BA_VideoGameplayBgTile(15u, 0u));
			ba_ui_finished = vs->finished;
		}
	}
}

void BA_VideoDrawNetStatus(u8 player, u8 waiting)
{
	SetTile(14u, 24u, BA_TILE_GLYPH_P);
	SetTile(15u, 24u, player == 1u ? BA_TILE_GLYPH_1 : BA_TILE_GLYPH_2);
	SetTile(14u, 25u, waiting ? BA_TILE_GLYPH_W : BA_VideoGameplayBgTile(14u, 25u));
}

void BA_VideoDrawGameplayStatic(void)
{
	/* Compatibility no-op: the stage background is painted once per match. */
}

u8 BA_VideoGetFieldTile(u8 field, u8 x, u8 y)
{
	if (field >= BA_FIELD_COUNT || x >= BA_FIELD_TILE_COLS || y >= (u8)(BA_FIELD_VISIBLE_TILE_ROWS + BA_FIELD_GUARD_TILE_ROWS)) {
		return BA_TILE_EMPTY;
	}
	if (y < BA_FIELD_VISIBLE_TILE_ROWS) {
		u8 sx = (field == BA_FIELD_P2) ? (u8)(BA_FIELD_P2_TILE_X + x) : (u8)(BA_FIELD_P1_TILE_X + x);
#if BA_STOCK_MODE3
		return GetTile(sx, (u8)(BA_FIELD_TILE_Y + y));
#else
		return vram[((u16)(BA_FIELD_TILE_Y + y) * BA_SCREEN_TILES_W) + sx];
#endif
	}
	return ba_video.guard[field][((u16)(y - BA_FIELD_VISIBLE_TILE_ROWS) * BA_FIELD_TILE_COLS) + x];
}


#define BA_START_WELL_TILE_Y ((u8)(BA_FIELD_TILE_Y + 6u))
#define BA_START_WELL_LOCAL_X 5u

static u8 BA_VideoStartOverlayIsCountdown(u8 overlay)
{
	return (u8)(overlay >= BA_START_OVERLAY_3 && overlay <= BA_START_OVERLAY_GO);
}

static void BA_VideoClearPromptOverlay(void)
{
	u8 x;
	for (x = 9u; x <= 19u; x++) {
		SetTile(x, 1u, BA_VideoGameplayBgTile(x, 1u));
	}
}

static void BA_VideoRestoreCountdownField(u8 field, const BA_Game *g)
{
	u8 logical_y;
	u8 cell_x;
	if (field >= BA_FIELD_COUNT || g == 0) return;
	logical_y = ba_ui_start_logical_y[field];
	if (logical_y >= BA_FIELD_LOGICAL_ROWS) return;

	/* The centered countdown occupies local tile columns 5 and 6, crossing the
	 * boundary between logical cells 2 and 3. Invalidate only those two cells,
	 * then repaint their one logical row from the real board state. */
	for (cell_x = 2u; cell_x <= 3u; cell_x++) {
		ba_video.shadow[field][BA_VIDEO_SHADOW_INDEX(cell_x, logical_y)] = BA_VIDEO_SHADOW_INVALID;
	}
	BA_VideoRebuildFieldRow(field, g, logical_y);
	ba_ui_start_logical_y[field] = 0xffu;
}

static void BA_VideoDrawCountdownField(u8 field, u8 overlay)
{
	u8 screen_x;
	u8 source_y;
	u8 tile;

	if (field >= BA_FIELD_COUNT) return;
	screen_x = (field == BA_FIELD_P2) ?
		(u8)(BA_FIELD_P2_TILE_X + BA_START_WELL_LOCAL_X) :
		(u8)(BA_FIELD_P1_TILE_X + BA_START_WELL_LOCAL_X);
	source_y = (u8)((((u16)(BA_START_WELL_TILE_Y - BA_FIELD_TILE_Y) * 8u) +
		ba_video.scroll[field]) >> 3u);
	ba_ui_start_logical_y[field] = (u8)(source_y >> 1u);

	if (overlay == BA_START_OVERLAY_3) tile = BA_TILE_GLYPH_3;
	else if (overlay == BA_START_OVERLAY_2) tile = BA_TILE_GLYPH_2;
	else if (overlay == BA_START_OVERLAY_1) tile = BA_TILE_GLYPH_1;
	else tile = BA_TILE_GLYPH_G;
	BA_VideoSetScreenTile(screen_x, BA_START_WELL_TILE_Y, tile);
	if (overlay == BA_START_OVERLAY_GO) {
		BA_VideoSetScreenTile((u8)(screen_x + 1u), BA_START_WELL_TILE_Y, BA_TILE_GLYPH_O);
	}
}

void BA_VideoDrawStartOverlay(const BA_Versus *vs, u8 overlay)
{
	u8 old_overlay;
	if (overlay > BA_START_OVERLAY_GO) overlay = BA_START_OVERLAY_NONE;
	if (overlay == ba_ui_start_overlay) return;
	old_overlay = ba_ui_start_overlay;

	if (old_overlay == BA_START_OVERLAY_PRESS_START) {
		BA_VideoClearPromptOverlay();
	}
	if (BA_VideoStartOverlayIsCountdown(old_overlay) &&
		!BA_VideoStartOverlayIsCountdown(overlay) && vs != 0) {
		BA_VideoRestoreCountdownField(BA_FIELD_P1, &vs->p1);
		BA_VideoRestoreCountdownField(BA_FIELD_P2, &vs->p2);
	}
	ba_ui_start_overlay = overlay;

	if (overlay == BA_START_OVERLAY_PRESS_START) {
		SetTile(9u, 1u, BA_TILE_GLYPH_P);
		SetTile(10u, 1u, BA_TILE_GLYPH_R);
		SetTile(11u, 1u, BA_TILE_GLYPH_E);
		SetTile(12u, 1u, BA_TILE_GLYPH_S);
		SetTile(13u, 1u, BA_TILE_GLYPH_S);
		SetTile(14u, 1u, BA_VideoGameplayBgTile(14u, 1u));
		SetTile(15u, 1u, BA_TILE_GLYPH_S);
		SetTile(16u, 1u, BA_TILE_GLYPH_T);
		SetTile(17u, 1u, BA_TILE_GLYPH_A);
		SetTile(18u, 1u, BA_TILE_GLYPH_R);
		SetTile(19u, 1u, BA_TILE_GLYPH_T);
	}
	else if (BA_VideoStartOverlayIsCountdown(overlay)) {
		BA_VideoDrawCountdownField(BA_FIELD_P1, overlay);
		BA_VideoDrawCountdownField(BA_FIELD_P2, overlay);
	}
}


static void BA_VideoDrawResultFillFieldRow(u8 field, u8 row_from_bottom)
{
	u8 x;
	u8 logical_y;
	u8 ty;

	if (field >= BA_FIELD_COUNT || row_from_bottom >= BA_VISIBLE_ROWS) {
		return;
	}

	/*
	 * The loss sweep is intentionally a display-only effect.  Do not mutate
	 * BA_Game::board after BA_VersusCheckWin(): netplay hashes and the completed
	 * match state remain identical on both peers while the local raster fills.
	 */
	logical_y = (u8)((BA_VISIBLE_ROWS - 1u) - row_from_bottom);
	ty = (u8)(logical_y * 2u);
	for (x = 0u; x < BA_PLAY_COLS; x++) {
		u8 quad;
		u8 tx = (u8)(x * 2u);
		u8 color = (u8)(x + row_from_bottom + ((field == BA_FIELD_P2) ? 3u : 0u));
		if (color >= BA_BLOCK_COLORS) color = (u8)(color - BA_BLOCK_COLORS);
		if (color >= BA_BLOCK_COLORS) color = (u8)(color - BA_BLOCK_COLORS);
		for (quad = 0u; quad < 4u; quad++) {
			BA_VideoWriteFieldTile(field, (u8)(tx + (quad & 1u)),
				(u8)(ty + (quad >> 1u)), BA_BLOCK_TILE(color, quad));
		}
	}
}

void BA_VideoDrawResultFillRow(const BA_Versus *vs, u8 row_from_bottom)
{
	if (vs == 0 || !vs->finished || row_from_bottom >= BA_VISIBLE_ROWS) {
		return;
	}

	if (vs->winner == 1u) {
		BA_VideoDrawResultFillFieldRow(BA_FIELD_P2, row_from_bottom);
	}
	else if (vs->winner == 2u) {
		BA_VideoDrawResultFillFieldRow(BA_FIELD_P1, row_from_bottom);
	}
	else {
		/* A simultaneous top-out/tied score fills both wells. */
		BA_VideoDrawResultFillFieldRow(BA_FIELD_P1, row_from_bottom);
		BA_VideoDrawResultFillFieldRow(BA_FIELD_P2, row_from_bottom);
	}
}

void BA_VideoDrawResultBanner(const BA_Versus *vs, u8 visible)
{
	u8 x;

	if (vs == 0 || !vs->finished) {
		ba_ui_result_banner_key = 0xffu;
		return;
	}
	{
		u8 key = (u8)((visible ? 0x80u : 0u) | (vs->winner & 3u));
		if (key == ba_ui_result_banner_key) return;
		ba_ui_result_banner_key = key;
	}

	/* Center four tiles are outside both playfields and become result text. */
	for (x = BA_FIELD_CENTER_GAP_X; x < (u8)(BA_FIELD_CENTER_GAP_X + BA_FIELD_CENTER_GAP_W); x++) {
		SetTile(x, 0u, BA_VideoGameplayBgTile(x, 0u));
	}

	if (!visible) {
		/* Hide the legacy game-over markers while the fill sweep is running. */
		for (x = 9u; x <= 19u; x++) {
			SetTile(x, 1u, BA_VideoGameplayBgTile(x, 1u));
		}
		return;
	}

	if (vs->winner == 1u || vs->winner == 2u) {
		SetTile(12u, 0u, BA_TILE_GLYPH_P);
		SetTile(13u, 0u, (vs->winner == 1u) ? BA_TILE_GLYPH_1 : BA_TILE_GLYPH_2);
		SetTile(14u, 0u, BA_VideoGameplayBgTile(14u, 0u));
		SetTile(15u, 0u, BA_TILE_GLYPH_W);
		SetTile(16u, 0u, BA_TILE_GLYPH_I);
		SetTile(17u, 0u, BA_TILE_GLYPH_N);
	}
	else {
		/* No D glyph is needed: TIE fits the existing compact font. */
		SetTile(13u, 0u, BA_TILE_GLYPH_T);
		SetTile(14u, 0u, BA_TILE_GLYPH_I);
		SetTile(15u, 0u, BA_TILE_GLYPH_E);
	}
}


static const u8 ba_well_text_try_level[] PROGMEM = {
	BA_TILE_GLYPH_T, BA_TILE_GLYPH_R, BA_TILE_GLYPH_Y, BA_TILE_EMPTY,
	BA_TILE_GLYPH_L, BA_TILE_GLYPH_E, BA_TILE_GLYPH_V, BA_TILE_GLYPH_E,
	BA_TILE_GLYPH_L, BA_TILE_EMPTY
};
static const u8 ba_well_text_play_again[] PROGMEM = {
	BA_TILE_GLYPH_A, BA_TILE_EMPTY, BA_TILE_GLYPH_P, BA_TILE_GLYPH_L,
	BA_TILE_GLYPH_A, BA_TILE_GLYPH_Y, BA_TILE_EMPTY, BA_TILE_GLYPH_A,
	BA_TILE_GLYPH_G, BA_TILE_GLYPH_A, BA_TILE_GLYPH_I, BA_TILE_GLYPH_N
};
static const u8 ba_well_text_title[] PROGMEM = {
	BA_TILE_GLYPH_B, BA_TILE_EMPTY, BA_TILE_GLYPH_T, BA_TILE_GLYPH_I,
	BA_TILE_GLYPH_T, BA_TILE_GLYPH_L, BA_TILE_GLYPH_E
};
static const u8 ba_well_text_pause[] PROGMEM = {
	BA_TILE_GLYPH_P, BA_TILE_GLYPH_A, BA_TILE_GLYPH_U, BA_TILE_GLYPH_S, BA_TILE_GLYPH_E
};
static const u8 ba_well_text_back[] PROGMEM = {
	BA_TILE_GLYPH_B, BA_TILE_GLYPH_A, BA_TILE_GLYPH_C, BA_TILE_GLYPH_K
};
static const u8 ba_well_text_quit[] PROGMEM = {
	BA_TILE_GLYPH_Q, BA_TILE_GLYPH_U, BA_TILE_GLYPH_I, BA_TILE_GLYPH_T
};

static void BA_VideoDrawWellText(u8 x, u8 y, const u8 *text, u8 count)
{
	while (count-- != 0u) {
		BA_VideoSetScreenTile(x++, y, pgm_read_byte(text++));
	}
}

void BA_VideoDrawResultPrompt(u8 visible, u8 retry_level)
{
	u8 x;
	u8 y;
	u8 key;

	if (!visible) {
		ba_ui_result_prompt_visible = 0u;
		return;
	}
	if (retry_level > BA_AI_LEVEL_MAX) retry_level = BA_AI_LEVEL_MAX;
	key = (u8)(0x80u | (retry_level & 0x0fu));
	if (ba_ui_result_prompt_visible == key) return;
	ba_ui_result_prompt_visible = key;

	/* Keep all offline result controls inside P1's well.  The black panel is
	 * deliberately written through the scroll-aware screen helper so the custom
	 * split-scroll mode and stock Mode 3 fallback behave identically. */
	for (y = 7u; y <= 13u; y++) {
		for (x = BA_FIELD_P1_TILE_X; x < (u8)(BA_FIELD_P1_TILE_X + BA_FIELD_TILE_COLS); x++) {
			BA_VideoSetScreenTile(x, y, BA_TILE_EMPTY);
		}
	}

	if (retry_level >= BA_AI_LEVEL_MIN) {
		/* "TRY LEVEL n" -- the next CPU level has already been adjusted by the
		 * frontend: win = harder, loss = easier. */
		BA_VideoDrawWellText(2u, 8u, ba_well_text_try_level,
			(u8)sizeof(ba_well_text_try_level));
		BA_VideoSetScreenTile(12u, 8u, BA_VideoDigitTile(retry_level));
		y = 10u;
	}
	else {
		y = 9u;
	}

	BA_VideoDrawWellText(1u, y, ba_well_text_play_again,
		(u8)sizeof(ba_well_text_play_again));
	y = (u8)(y + 2u);
	BA_VideoDrawWellText(4u, y, ba_well_text_title,
		(u8)sizeof(ba_well_text_title));
}


static void BA_VideoFillPauseWellBox(void)
{
	u8 x;
	u8 y;
	for (y = 7u; y <= 13u; y++) {
		for (x = 3u; x <= 10u; x++) {
			BA_VideoSetScreenTile(x, y, BA_TILE_EMPTY);
		}
	}
}

void BA_VideoClearPauseMenu(void)
{
	if (ba_ui_pause_key == 0xffu) return;
	/* The menu overwrites live field source tiles.  Invalidating the field is
	 * sufficient: the normal dirty rebuild immediately restores those cells on
	 * the first resumed frame.  Pause exit is rare, so this costs no gameplay
	 * hot-path work. */
	BA_VideoInvalidateAllFields();
	ba_ui_pause_key = 0xffu;
}

void BA_VideoDrawPauseMenu(u8 visible, u8 selected)
{
	u8 key;

	if (!visible) {
		BA_VideoClearPauseMenu();
		return;
	}
	if (selected > 1u) selected = 0u;
	key = selected;
	if (ba_ui_pause_key == key) return;

	BA_VideoFillPauseWellBox();

	BA_VideoDrawWellText(5u, 8u, ba_well_text_pause,
		(u8)sizeof(ba_well_text_pause));
	BA_VideoSetScreenTile(4u, 10u, (selected == 0u) ? BA_TILE_GLYPH_GT : BA_TILE_EMPTY);
	BA_VideoDrawWellText(5u, 10u, ba_well_text_back,
		(u8)sizeof(ba_well_text_back));
	BA_VideoSetScreenTile(4u, 12u, (selected == 1u) ? BA_TILE_GLYPH_GT : BA_TILE_EMPTY);
	BA_VideoDrawWellText(5u, 12u, ba_well_text_quit,
		(u8)sizeof(ba_well_text_quit));
	ba_ui_pause_key = key;
}


static u8 BA_VideoDigitTile(u8 value)
{
	switch (value) {
	case 1u: return BA_TILE_GLYPH_1;
	case 2u: return BA_TILE_GLYPH_2;
	case 3u: return BA_TILE_GLYPH_3;
	case 4u: return BA_TILE_GLYPH_4;
	case 5u: return BA_TILE_GLYPH_5;
	case 6u: return BA_TILE_GLYPH_6;
	case 7u: return BA_TILE_GLYPH_7;
	case 8u: return BA_TILE_GLYPH_8;
	default: return BA_TILE_GLYPH_9;
	}
}

static void BA_VideoTitleSetBlock(u8 tx, u8 ty, u8 color)
{
	SetTile(tx, ty, BA_BLOCK_TILE(color, BA_BLOCK_QUAD_UL));
	SetTile((u8)(tx + 1u), ty, BA_BLOCK_TILE(color, BA_BLOCK_QUAD_UR));
	SetTile(tx, (u8)(ty + 1u), BA_BLOCK_TILE(color, BA_BLOCK_QUAD_BL));
	SetTile((u8)(tx + 1u), (u8)(ty + 1u), BA_BLOCK_TILE(color, BA_BLOCK_QUAD_BR));
}

static void BA_VideoTitleSetGarbage(u8 tx, u8 ty, u8 grey)
{
	u8 base = grey ? BA_TILE_GREY_GARBAGE_BASE : BA_TILE_GARBAGE_BASE;
	SetTile(tx, ty, BA_GARBAGE_TILE(base, 0u));
	SetTile((u8)(tx + 1u), ty, BA_GARBAGE_TILE(base, 1u));
	SetTile(tx, (u8)(ty + 1u), BA_GARBAGE_TILE(base, 2u));
	SetTile((u8)(tx + 1u), (u8)(ty + 1u), BA_GARBAGE_TILE(base, 3u));
}

static void BA_VideoClearTitleStatus(void)
{
	u8 x;
	for (x = 10u; x <= 19u; x++) {
		SetTile(x, 18u, BA_VideoGameplayBgTile(x, 18u));
	}
}

static void BA_VideoTitleDrawPrompt(u8 visible)
{
	if (visible) {
		SetTile(11u, 22u, BA_TILE_GLYPH_A);
		SetTile(13u, 22u, BA_TILE_GLYPH_S);
		SetTile(14u, 22u, BA_TILE_GLYPH_T);
		SetTile(15u, 22u, BA_TILE_GLYPH_A);
		SetTile(16u, 22u, BA_TILE_GLYPH_R);
		SetTile(17u, 22u, BA_TILE_GLYPH_T);
	}
	else {
		SetTile(11u, 22u, BA_VideoGameplayBgTile(11u, 22u));
		SetTile(13u, 22u, BA_VideoGameplayBgTile(13u, 22u));
		SetTile(14u, 22u, BA_VideoGameplayBgTile(14u, 22u));
		SetTile(15u, 22u, BA_VideoGameplayBgTile(15u, 22u));
		SetTile(16u, 22u, BA_VideoGameplayBgTile(16u, 22u));
		SetTile(17u, 22u, BA_VideoGameplayBgTile(17u, 22u));
	}
	SetTile(11u, 23u, BA_TILE_GLYPH_B);
	SetTile(13u, 23u, BA_TILE_GLYPH_Q);
	SetTile(14u, 23u, BA_TILE_GLYPH_U);
	SetTile(15u, 23u, BA_TILE_GLYPH_I);
	SetTile(16u, 23u, BA_TILE_GLYPH_T);
}

static void BA_VideoTitleDrawDecor(u8 anim_tick)
{
	u8 phase = (u8)((anim_tick >> 3u) & 7u);
	u8 row;
	for (row = 0u; row < 4u; row++) {
		u8 left_color = (u8)((phase + row) % 6u);
		u8 right_color = (u8)((phase + 3u + row) % 6u);
		BA_VideoTitleSetBlock(2u, (u8)(5u + (row * 4u)), left_color);
		BA_VideoTitleSetBlock(25u, (u8)(5u + (row * 4u)), right_color);
	}
	BA_VideoTitleSetGarbage(1u, 20u, (u8)((anim_tick >> 5u) & 1u));
	BA_VideoTitleSetGarbage(27u, 20u, (u8)(((anim_tick >> 5u) + 1u) & 1u));
	BA_VideoTitleDrawPrompt((u8)(((anim_tick >> 4u) & 1u) == 0u));
}

void BA_VideoEnterTitle(void)
{
	u8 x;
	u8 y;
	ClearVram();
	BA_VideoUseNormalVram(1u);
	ba_title_selected = 0xffu;
	ba_title_ai_level = 0xffu;
	ba_title_status = 0xffu;
	ba_title_anim_tick = 0u;
	ba_gameplay_bg_theme = 0u;

	for (y = 0u; y < BA_SCREEN_TILES_H; y++) {
		for (x = 0u; x < BA_SCREEN_TILES_W; x++) {
			SetTile(x, y, BA_VideoGameplayBgTile(x, y));
		}
	}

	/* Decorative title accents using in-game panel/garbage art. */
	BA_VideoTitleSetBlock(3u, 3u, 0u);
	BA_VideoTitleSetBlock(5u, 4u, 1u);
	BA_VideoTitleSetBlock(22u, 3u, 2u);
	BA_VideoTitleSetBlock(24u, 4u, 3u);
	for (x = 8u; x <= 21u; x++) {
		SetTile(x, 8u, BA_TILE_FRAME);
		SetTile(x, 16u, BA_TILE_FRAME);
	}
	for (y = 9u; y < 16u; y++) {
		SetTile(8u, y, BA_TILE_FRAME);
		SetTile(21u, y, BA_TILE_FRAME);
	}

	/* BLOCK ATTACK */
	SetTile(9u, 5u, BA_TILE_GLYPH_B);
	SetTile(10u, 5u, BA_TILE_GLYPH_L);
	SetTile(11u, 5u, BA_TILE_GLYPH_O);
	SetTile(12u, 5u, BA_TILE_GLYPH_C);
	SetTile(13u, 5u, BA_TILE_GLYPH_K);
	SetTile(14u, 5u, BA_TILE_EMPTY);
	SetTile(15u, 5u, BA_TILE_GLYPH_A);
	SetTile(16u, 5u, BA_TILE_GLYPH_T);
	SetTile(17u, 5u, BA_TILE_GLYPH_T);
	SetTile(18u, 5u, BA_TILE_GLYPH_A);
	SetTile(19u, 5u, BA_TILE_GLYPH_C);
	SetTile(20u, 5u, BA_TILE_GLYPH_K);

	/* SINGLE / LEVEL */
#if BA_ENABLE_AI
	SetTile(10u, 10u, BA_TILE_GLYPH_S);
	SetTile(11u, 10u, BA_TILE_GLYPH_I);
	SetTile(12u, 10u, BA_TILE_GLYPH_N);
	SetTile(13u, 10u, BA_TILE_GLYPH_G);
	SetTile(14u, 10u, BA_TILE_GLYPH_L);
	SetTile(15u, 10u, BA_TILE_GLYPH_E);
	SetTile(16u, 10u, BA_TILE_EMPTY);
	SetTile(18u, 10u, BA_TILE_GLYPH_L);
	SetTile(19u, 10u, BA_TILE_GLYPH_E);
	SetTile(20u, 10u, BA_TILE_GLYPH_V);
	SetTile(21u, 10u, BA_TILE_GLYPH_E);
	SetTile(22u, 10u, BA_TILE_GLYPH_L);
#endif

	/* VERSUS */
	SetTile(10u, 12u, BA_TILE_GLYPH_V);
	SetTile(11u, 12u, BA_TILE_GLYPH_E);
	SetTile(12u, 12u, BA_TILE_GLYPH_R);
	SetTile(13u, 12u, BA_TILE_GLYPH_S);
	SetTile(14u, 12u, BA_TILE_GLYPH_U);
	SetTile(15u, 12u, BA_TILE_GLYPH_S);

	/* UZENET */
	SetTile(10u, 14u, BA_TILE_GLYPH_U);
	SetTile(11u, 14u, BA_TILE_GLYPH_Z);
	SetTile(12u, 14u, BA_TILE_GLYPH_E);
	SetTile(13u, 14u, BA_TILE_GLYPH_N);
	SetTile(14u, 14u, BA_TILE_GLYPH_E);
	SetTile(15u, 14u, BA_TILE_GLYPH_T);

	BA_VideoTitleDrawDecor(ba_title_anim_tick);
}

void BA_VideoDrawTitleMenu(u8 selected, u8 ai_level, u8 status)
{
	ba_title_anim_tick++;
	BA_VideoTitleDrawDecor(ba_title_anim_tick);
	if (selected > 2u) selected = 0u;
	if (ai_level < 1u) ai_level = 1u;
	if (ai_level > 9u) ai_level = 9u;
	if (status > BA_TITLE_STATUS_NET_ERROR) status = BA_TITLE_STATUS_NONE;

	if (selected != ba_title_selected) {
		SetTile(8u, 10u, (selected == 0u) ? BA_TILE_GLYPH_GT : BA_VideoGameplayBgTile(8u, 10u));
		SetTile(8u, 12u, (selected == 1u) ? BA_TILE_GLYPH_GT : BA_VideoGameplayBgTile(8u, 12u));
		SetTile(8u, 14u, (selected == 2u) ? BA_TILE_GLYPH_GT : BA_VideoGameplayBgTile(8u, 14u));
		ba_title_selected = selected;
	}
	if (BA_ENABLE_AI && ai_level != ba_title_ai_level) {
		SetTile(24u, 10u, BA_VideoDigitTile(ai_level));
		ba_title_ai_level = ai_level;
	}
	if (status != ba_title_status) {
		BA_VideoClearTitleStatus();
		if (status == BA_TITLE_STATUS_WAIT) {
			SetTile(13u, 18u, BA_TILE_GLYPH_W);
			SetTile(14u, 18u, BA_TILE_GLYPH_A);
			SetTile(15u, 18u, BA_TILE_GLYPH_I);
			SetTile(16u, 18u, BA_TILE_GLYPH_T);
		}
		else if (status == BA_TITLE_STATUS_NET_ERROR) {
			SetTile(12u, 18u, BA_TILE_GLYPH_E);
			SetTile(13u, 18u, BA_TILE_GLYPH_R);
			SetTile(14u, 18u, BA_TILE_GLYPH_R);
			SetTile(15u, 18u, BA_TILE_GLYPH_O);
			SetTile(16u, 18u, BA_TILE_GLYPH_R);
		}
		else if (status == BA_TITLE_STATUS_NET_OFF) {
			SetTile(12u, 18u, BA_TILE_GLYPH_N);
			SetTile(13u, 18u, BA_TILE_GLYPH_E);
			SetTile(14u, 18u, BA_TILE_GLYPH_T);
			SetTile(15u, 18u, BA_TILE_EMPTY);
			SetTile(16u, 18u, BA_TILE_GLYPH_O);
			SetTile(17u, 18u, BA_TILE_GLYPH_F);
			SetTile(18u, 18u, BA_TILE_GLYPH_F);
		}
		ba_title_status = status;
	}
}

void BA_VideoBeginGameplay(void)
{
	u8 field;
	for (field = 0u; field < BA_FIELD_COUNT; field++) {
		ba_panel_anim_valid[field] = 0u;
		BA_RenderSetIdleAnimCell(field, 0, 0u, 0u, 0u);
	}
	ba_panel_anim_phase_valid = 0u;
	ba_panel_anim_cycle_slot = 0u;
	u8 x;
	u8 y;

	/*
	 * One-time stage paint.  Fill the whole tilemap with the selected theme;
	 * BA_VideoRebuildFields() immediately covers both well rectangles with
	 * black empty cells / panels / garbage.  From then on the background is
	 * immutable except where transient HUD text restores the exact tile it
	 * covered.
	 */
	for (y = 0u; y < BA_SCREEN_TILES_H; y++) {
		for (x = 0u; x < BA_SCREEN_TILES_W; x++) {
			SetTile(x, y, BA_VideoGameplayBgTile(x, y));
		}
	}

	/* The two wells are opaque black windows over the stage background. */
	for (y = BA_FIELD_TILE_Y; y < (u8)(BA_FIELD_TILE_Y + BA_FIELD_TILE_H); y++) {
		for (x = 0u; x < BA_FIELD_TILE_COLS; x++) {
			SetTile((u8)(BA_FIELD_P1_TILE_X + x), y, BA_TILE_EMPTY);
			SetTile((u8)(BA_FIELD_P2_TILE_X + x), y, BA_TILE_EMPTY);
		}
	}
	ba_ui_start_logical_y[BA_FIELD_P1] = 0xffu;
	ba_ui_start_logical_y[BA_FIELD_P2] = 0xffu;
	ba_ui_p1_garbage = 0xffu;
	ba_ui_p2_garbage = 0xffu;
	ba_ui_p1_garbage_gray = 0xffu;
	ba_ui_p2_garbage_gray = 0xffu;
	ba_ui_garbage_scan_row = BA_VISIBLE_ROWS;
	ba_ui_p1_garbage_cells = 0u;
	ba_ui_p2_garbage_cells = 0u;
	ba_ui_p1_garbage_scan_gray = 0u;
	ba_ui_p2_garbage_scan_gray = 0u;
	ba_ui_p1_garbage_serial = 0xffffu;
	ba_ui_p2_garbage_serial = 0xffffu;
	ba_ui_garbage_scan_active = 1u;
	ba_ui_flags = 0xffu;
	ba_ui_finished = 0xffu;
	ba_ui_start_overlay = 0xffu;
	ba_ui_result_banner_key = 0xffu;
	ba_ui_result_prompt_visible = 0xffu;
	ba_ui_pause_key = 0xffu;
	ba_ui_effect_bits = 0u;
	BA_VideoInvalidateAllFields();
}
