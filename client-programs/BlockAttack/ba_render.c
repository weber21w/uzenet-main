#include "ba_render.h"
#include "ba_particles.h"
#include "ba_video.h"

typedef struct {
    const BA_Game *game;
    u8 x;
    u8 y;
    u8 active;
} BA_IdleAnimVisual;

static BA_IdleAnimVisual ba_idle_anim[BA_FIELD_COUNT];

void BA_RenderInit(void)
{
    u8 field;
    for (field = 0u; field < BA_FIELD_COUNT; field++) {
        ba_idle_anim[field].game = 0;
        ba_idle_anim[field].active = 0u;
    }
	BA_RenderClear();
}

void BA_RenderSetIdleAnimCell(u8 field, const BA_Game *g, u8 x, u8 y, u8 active)
{
    if (field >= BA_FIELD_COUNT) return;
    ba_idle_anim[field].game = g;
    ba_idle_anim[field].x = x;
    ba_idle_anim[field].y = y;
    ba_idle_anim[field].active = active;
}

void BA_RenderClear(void)
{
	u8 x;
	u8 y;
	for (y = 0u; y < BA_SCREEN_TILES_H; y++) {
		for (x = 0u; x < BA_SCREEN_TILES_W; x++) {
			SetTile(x, y, BA_TILE_EMPTY);
		}
	}
}

u8 BA_RenderCellTile(BA_Cell block)
{
	return BA_RenderCellQuadTile(block, BA_BLOCK_QUAD_UL);
}

u8 BA_RenderCellQuadTile(BA_Cell block, u8 quad)
{
	u8 color;
	u16 state_bits;
	u16 timer_bits;
	quad &= 3u;

	if ((block & BA_CELL_COLOR_MASK) == BA_CELL_SPECIAL_COLOR) {
		u8 special = (u8)((block & BA_CELL_SPECIAL_MASK) >> BA_CELL_SPECIAL_SHIFT);
		if (special == BA_CELL_SPECIAL_GRAY) return (u8)(BA_TILE_GREY_GARBAGE_BASE + quad);
		if (special == BA_CELL_SPECIAL_GARBAGE) return (u8)(BA_TILE_GARBAGE_BASE + quad);
		return BA_TILE_EMPTY;
	}

	color = (u8)(block & BA_CELL_COLOR_MASK);
	state_bits = (u16)(block & BA_CELL_STATE_MASK);
	timer_bits = (u16)(block & BA_CELL_TIMER_MASK);
	if (state_bits == (BA_CELL_STATE_WAITING << BA_CELL_STATE_SHIFT)) {
		if (timer_bits <= (BA_MATCH_FLASH_STEPS << BA_CELL_TIMER_SHIFT) &&
				(timer_bits & (1u << BA_CELL_TIMER_SHIFT))) {
			return BA_BLOCK_TILE(color, quad);
		}
		return BA_BLOCK_MATCH_TILE(color, quad);
	}
	if (state_bits == (BA_CELL_STATE_HANGING << BA_CELL_STATE_SHIFT) &&
			timer_bits > ((BA_HANGTIME - BA_GARBAGE_REVEAL_FLASH_STEPS) << BA_CELL_TIMER_SHIFT)) {
		return BA_BLOCK_MATCH_TILE(color, quad);
	}
	return BA_BLOCK_TILE(color, quad);
}

u8 BA_RenderCellTileAt(const BA_Game *g, u8 x, u8 y)
{
    return BA_RenderCellQuadTileAt(g, x, y, BA_BLOCK_QUAD_UL);
}

#if BA_EXPERIMENTAL_SPLIT_SCROLL
static u8 BA_RenderCursorComposite(BA_Cell block, u8 quad)
{
    u8 special;
    quad &= 3u;
    if ((block & BA_CELL_COLOR_MASK) == BA_CELL_SPECIAL_COLOR) {
        special = (u8)((block & BA_CELL_SPECIAL_MASK) >> BA_CELL_SPECIAL_SHIFT);
        if (special == BA_CELL_SPECIAL_GRAY) return (u8)(BA_TILE_CURSOR_GREY_BASE + quad);
        if (special == BA_CELL_SPECIAL_GARBAGE) return (u8)(BA_TILE_CURSOR_GARBAGE_BASE + quad);
        return (u8)(BA_TILE_CURSOR_EMPTY_BASE + quad);
    }
    return (u8)(BA_TILE_CURSOR_BLOCK_BASE +
        ((u8)(block & BA_CELL_COLOR_MASK) * BA_BLOCK_VARIANTS) + quad);
}
#endif

static inline u8 BA_RenderNormalGarbageSliceAt(const BA_Game *g, u8 x, u8 y, u8 quad)
{
    BA_Cell block = g->board[x][y];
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

static u8 BA_RenderIdleAnimActive(const BA_Game *g, u8 x, u8 y)
{
    const BA_IdleAnimVisual *a = &ba_idle_anim[0];
    if (a->active && a->game == g && a->x == x && a->y == y) return 1u;
    a = &ba_idle_anim[1];
    return (u8)(a->active && a->game == g && a->x == x && a->y == y);
}

static u8 BA_RenderCellBaseTileAt(const BA_Game *g, u8 x, u8 y, u8 *flat_empty)
{
    BA_Cell block = g->board[x][y];
    u8 color;
    u16 state_bits;
    u16 timer_bits;

    if ((block & BA_CELL_COLOR_MASK) == BA_CELL_SPECIAL_COLOR) {
        u8 special = (u8)((block & BA_CELL_SPECIAL_MASK) >> BA_CELL_SPECIAL_SHIFT);
        if (special == BA_CELL_SPECIAL_GRAY) { *flat_empty = 0u; return BA_TILE_GREY_GARBAGE_BASE; }
        if (special == BA_CELL_SPECIAL_GARBAGE) { *flat_empty = 0u; return BA_TILE_GARBAGE_BASE; }
        *flat_empty = 1u;
        return BA_TILE_EMPTY;
    }
    *flat_empty = 0u;

    color = (u8)(block & BA_CELL_COLOR_MASK);
    state_bits = (u16)(block & BA_CELL_STATE_MASK);
    timer_bits = (u16)(block & BA_CELL_TIMER_MASK);

    if (y == 0u && state_bits == 0u) {
        return BA_BLOCK_INCOMING_TILE(color, BA_BLOCK_QUAD_UL);
    }
    if (state_bits == (BA_CELL_STATE_WAITING << BA_CELL_STATE_SHIFT)) {
        if (timer_bits <= (BA_MATCH_FLASH_STEPS << BA_CELL_TIMER_SHIFT) &&
                (timer_bits & (1u << BA_CELL_TIMER_SHIFT))) {
            return (u8)(BA_TILE_BLOCK_BASE + (color * BA_BLOCK_VARIANTS));
        }
        return (u8)(BA_TILE_MATCH_BLOCK_BASE + (color * BA_BLOCK_VARIANTS));
    }
    if (state_bits == (BA_CELL_STATE_HANGING << BA_CELL_STATE_SHIFT) &&
            timer_bits > ((BA_HANGTIME - BA_GARBAGE_REVEAL_FLASH_STEPS) << BA_CELL_TIMER_SHIFT)) {
        return (u8)(BA_TILE_MATCH_BLOCK_BASE + (color * BA_BLOCK_VARIANTS));
    }
    if (state_bits == 0u && BA_RenderIdleAnimActive(g, x, y)) {
        return BA_BLOCK_ANIM_TILE(color, BA_BLOCK_QUAD_UL);
    }
    return (u8)(BA_TILE_BLOCK_BASE + (color * BA_BLOCK_VARIANTS));
}

u8 BA_RenderCellQuadTileAt(const BA_Game *g, u8 x, u8 y, u8 quad)
{
#if BA_EXPERIMENTAL_SPLIT_SCROLL
    /* Cursor composites replace only the two outer corners of the selected pair. */
    if (!g->game_over && g->cursor_x < (BA_PLAY_COLS - 1u) &&
            g->cursor_y < BA_VISIBLE_ROWS && y == (u8)(g->cursor_y + 1u)) {
        if (x == g->cursor_x && (quad == BA_BLOCK_QUAD_UL || quad == BA_BLOCK_QUAD_BL)) {
            return BA_RenderCursorComposite(g->board[x][y], quad);
        }
        if (x == (u8)(g->cursor_x + 1u) &&
                (quad == BA_BLOCK_QUAD_UR || quad == BA_BLOCK_QUAD_BR)) {
            return BA_RenderCursorComposite(g->board[x][y], quad);
        }
    }
#endif
    {
        BA_Cell block = g->board[x][y];
        if ((block & BA_CELL_COLOR_MASK) == BA_CELL_SPECIAL_COLOR &&
                ((block & BA_CELL_SPECIAL_MASK) >> BA_CELL_SPECIAL_SHIFT) == BA_CELL_SPECIAL_GARBAGE) {
            return BA_RenderNormalGarbageSliceAt(g, x, y, quad);
        }
    }
    {
        u8 flat_empty;
        u8 base = BA_RenderCellBaseTileAt(g, x, y, &flat_empty);
        return flat_empty ? BA_TILE_EMPTY : (u8)(base + (quad & 3u));
    }
}

void BA_RenderCellMetaTilesAt(const BA_Game *g, u8 x, u8 y, u8 tiles[4])
{
    BA_Cell block = g->board[x][y];
    u8 q;
    if ((block & BA_CELL_COLOR_MASK) == BA_CELL_SPECIAL_COLOR &&
            ((block & BA_CELL_SPECIAL_MASK) >> BA_CELL_SPECIAL_SHIFT) == BA_CELL_SPECIAL_GARBAGE) {
        for (q = 0u; q < 4u; q++) tiles[q] = BA_RenderNormalGarbageSliceAt(g, x, y, q);
    }
    else {
        u8 flat_empty;
        u8 base = BA_RenderCellBaseTileAt(g, x, y, &flat_empty);
        if (flat_empty) {
            tiles[0] = BA_TILE_EMPTY;
            tiles[1] = BA_TILE_EMPTY;
            tiles[2] = BA_TILE_EMPTY;
            tiles[3] = BA_TILE_EMPTY;
        }
        else {
            for (q = 0u; q < 4u; q++) tiles[q] = (u8)(base + q);
        }
    }

#if BA_EXPERIMENTAL_SPLIT_SCROLL
    if (!g->game_over && g->cursor_x < (BA_PLAY_COLS - 1u) &&
            g->cursor_y < BA_VISIBLE_ROWS && y == (u8)(g->cursor_y + 1u)) {
        BA_Cell block = g->board[x][y];
        if (x == g->cursor_x) {
            tiles[BA_BLOCK_QUAD_UL] = BA_RenderCursorComposite(block, BA_BLOCK_QUAD_UL);
            tiles[BA_BLOCK_QUAD_BL] = BA_RenderCursorComposite(block, BA_BLOCK_QUAD_BL);
        }
        else if (x == (u8)(g->cursor_x + 1u)) {
            tiles[BA_BLOCK_QUAD_UR] = BA_RenderCursorComposite(block, BA_BLOCK_QUAD_UR);
            tiles[BA_BLOCK_QUAD_BR] = BA_RenderCursorComposite(block, BA_BLOCK_QUAD_BR);
        }
    }
#endif
}

#if BA_MODE3_CURSOR_SPRITES
static void BA_RenderHideCursorSprites(u8 first)
{
    u8 i;
    for (i = 0u; i < BA_CURSOR_SPRITES_PER_PLAYER; i++) {
        sprites[(u8)(first + i)].flags = (u8)(SPRITE_BANK0 | SPRITE_OFF);
        sprites[(u8)(first + i)].x = 0u;
        sprites[(u8)(first + i)].y = (u8)(BA_SCREEN_TILES_H * 8u);
    }
}

static void BA_RenderPlaceCursorSprites(const BA_Game *g, u8 field_tile_x, u8 first)
{
    u8 px;
    u8 py;

    if (g->game_over || g->cursor_x >= (BA_PLAY_COLS - 1u) || g->cursor_y >= BA_VISIBLE_ROWS) {
        BA_RenderHideCursorSprites(first);
        return;
    }

    /*
     * cursor_y is bottom-origin and addresses board row cursor_y+1.  The visible
     * field is top-origin, therefore logical display row = 11-cursor_y.
     */
    px = (u8)((field_tile_x * 8u) + (g->cursor_x * 16u));
    py = (u8)((BA_FIELD_TOP_TILE_Y * 8u) + ((BA_VISIBLE_ROWS - 1u - g->cursor_y) * 16u));

    sprites[first + 0u].x = px;
    sprites[first + 0u].y = py;
    sprites[first + 0u].tileIndex = BA_TILE_CURSOR_SPRITE_UL;
    sprites[first + 0u].flags = SPRITE_BANK0;

    sprites[first + 1u].x = (u8)(px + 24u);
    sprites[first + 1u].y = py;
    sprites[first + 1u].tileIndex = BA_TILE_CURSOR_SPRITE_UR;
    sprites[first + 1u].flags = SPRITE_BANK0;

    sprites[first + 2u].x = px;
    sprites[first + 2u].y = (u8)(py + 8u);
    sprites[first + 2u].tileIndex = BA_TILE_CURSOR_SPRITE_BL;
    sprites[first + 2u].flags = SPRITE_BANK0;

    sprites[first + 3u].x = (u8)(px + 24u);
    sprites[first + 3u].y = (u8)(py + 8u);
    sprites[first + 3u].tileIndex = BA_TILE_CURSOR_SPRITE_BR;
    sprites[first + 3u].flags = SPRITE_BANK0;
}

void BA_RenderUpdateCursorSprites(const BA_Versus *vs)
{
    if (vs == 0) {
        BA_RenderHideCursorSprites(0u);
        BA_RenderHideCursorSprites(BA_CURSOR_SPRITES_PER_PLAYER);
        return;
    }
    BA_RenderPlaceCursorSprites(&vs->p1, BA_P1_FIELD_TILE_X, 0u);
    BA_RenderPlaceCursorSprites(&vs->p2, BA_P2_FIELD_TILE_X, BA_CURSOR_SPRITES_PER_PLAYER);
}
#else
void BA_RenderUpdateCursorSprites(const BA_Versus *vs)
{
    (void)vs;
}
#endif

static void BA_DrawMetatileCell(const BA_Game *g, u8 bx, u8 by, u8 cell_x, u8 cell_y, u8 board_y)
{
	u8 tx = (u8)(bx + (cell_x * 2u));
	u8 ty = (u8)(by + (cell_y * 2u));
	SetTile(tx, ty, BA_RenderCellQuadTileAt(g, cell_x, board_y, BA_BLOCK_QUAD_UL));
	SetTile((u8)(tx + 1u), ty, BA_RenderCellQuadTileAt(g, cell_x, board_y, BA_BLOCK_QUAD_UR));
	SetTile(tx, (u8)(ty + 1u), BA_RenderCellQuadTileAt(g, cell_x, board_y, BA_BLOCK_QUAD_BL));
	SetTile((u8)(tx + 1u), (u8)(ty + 1u), BA_RenderCellQuadTileAt(g, cell_x, board_y, BA_BLOCK_QUAD_BR));
}

static void BA_DrawBoard(const BA_Game *g, u8 bx, u8 by)
{
	u8 x;
	u8 y;
	for (y = 0u; y < BA_VISIBLE_ROWS; y++) {
		for (x = 0u; x < BA_PLAY_COLS; x++) {
			u8 src_y = (u8)(BA_VISIBLE_ROWS - y);
			BA_DrawMetatileCell(g, bx, by, x, y, src_y);
		}
	}
}

static void BA_RenderSpawnGameParticles(BA_Game *g, u8 bx, u8 by, u8 scroll_px)
{
	u8 i;
	for (i = 0u; i < g->pop_count; i++) {
		u8 y = g->pop_y[i];
		if (y <= BA_VISIBLE_ROWS) {
			/*
			 * Row 0 is partially visible while the incoming row rises.  Match
			 * detection already permits it whenever pixels > 0, so its pop must
			 * produce the same effect instead of disappearing silently.
			 */
			u8 cell_y = (u8)(BA_VISIBLE_ROWS - y);
			BA_SpawnScrolledCellParticles(bx, by, g->pop_x[i], cell_y, scroll_px, g->pop_color[i]);
		}
	}
	g->pop_count = 0u;
	g->event_flags &= (u8)~BA_GAME_EVENT_POP;
}

void BA_RenderSpawnPendingParticles(BA_Versus *vs)
{
	BA_RenderSpawnGameParticles(&vs->p1, BA_P1_FIELD_TILE_X, BA_FIELD_TOP_TILE_Y, ba_video.scroll[BA_FIELD_P1]);
	BA_RenderSpawnGameParticles(&vs->p2, BA_P2_FIELD_TILE_X, BA_FIELD_TOP_TILE_Y, ba_video.scroll[BA_FIELD_P2]);
}

void BA_SpawnScrolledCellParticles(u8 field_x_tile, u8 field_y_tile, u8 cell_x, u8 cell_y, u8 scroll_px, u8 color)
{
	u8 px = (u8)(((field_x_tile + (cell_x * 2u)) * 8u));
	s16 py = (s16)(((field_y_tile + (cell_y * 2u)) * 8u));
	py -= (s16)(scroll_px & 15u);
	if (py < 0) {
		py = 0;
	}
	if (py > (s16)((BA_SCREEN_TILES_H * 8u) - 1u)) {
		py = (s16)((BA_SCREEN_TILES_H * 8u) - 1u);
	}
	BA_ParticlesSpawnBlock(px, (u8)py, color);
}

void BA_SpawnCellParticles(u8 field_x_tile, u8 field_y_tile, u8 cell_x, u8 cell_y, u8 color)
{
	BA_SpawnScrolledCellParticles(field_x_tile, field_y_tile, cell_x, cell_y, 0u, color);
}

void BA_RenderVersus(const BA_Versus *vs)
{
	BA_RenderClear();
	BA_DrawBoard(&vs->p1, BA_P1_FIELD_TILE_X, BA_FIELD_TOP_TILE_Y);
	BA_DrawBoard(&vs->p2, BA_P2_FIELD_TILE_X, BA_FIELD_TOP_TILE_Y);
	BA_ParticlesDraw();
}
