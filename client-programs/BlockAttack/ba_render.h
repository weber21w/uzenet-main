#ifndef BA_RENDER_H
#define BA_RENDER_H

#include <uzebox.h>
#include "ba_game.h"

#define BA_SCREEN_TILES_W 30u
#define BA_SCREEN_TILES_H 26u

/*
 * NTSC-safe gameplay layout for 2x2 block metatiles:
 *   x 0:       background-only safe gutter
 *   P1 field:  x 1..12
 *   center UI: x 13..16
 *   P2 field:  x 17..28
 *   x 29:      background-only safe gutter
 *   gameplay starts at tile row 2, giving 24 visible tile rows = 12 blocks.
 */
#define BA_P1_FIELD_TILE_X 1u
#define BA_P2_FIELD_TILE_X 17u
#define BA_FIELD_TOP_TILE_Y 2u

#define BA_BLOCK_TILE_W 2u
#define BA_BLOCK_TILE_H 2u
#ifndef BA_FIELD_TILE_COLS
#define BA_FIELD_TILE_COLS (BA_PLAY_COLS * BA_BLOCK_TILE_W)
#endif
#define BA_VISIBLE_FIELD_TILE_ROWS (BA_VISIBLE_ROWS * BA_BLOCK_TILE_H)

#define BA_TILE_EMPTY 0u
#define BA_TILE_FRAME 1u

/* Normal garbage is rendered as one continuous TA-like slab.  IDs 2..5 are
 * its four true object-corner slices; IDs 213..217 are edge/fill slices.
 * Gray garbage retains the compact per-cell 16x16 art at IDs 6..9. */
#define BA_TILE_GARBAGE_BASE 2u
#define BA_TILE_GREY_GARBAGE_BASE 6u
#define BA_GARBAGE_TILE(base, quad) (u8)((base) + ((quad) & 3u))
#define BA_TILE_GARBAGE_EDGE_TOP 213u
#define BA_TILE_GARBAGE_EDGE_BOTTOM 214u
#define BA_TILE_GARBAGE_EDGE_LEFT 215u
#define BA_TILE_GARBAGE_EDGE_RIGHT 216u
#define BA_TILE_GARBAGE_FILL 217u

/* Tile 95 was an unused legacy HANG marker; reuse it for Y so result/pause
 * text can live inside the wells without increasing the compact tile bank. */
#define BA_TILE_GLYPH_Y 95u
#define BA_TILE_WAIT 96u

/*
 * Block art contract:
 *   one logical block is a 2x2 metatile made from 4 8x8 quadrant tiles.
 *   normal blocks occupy 10..33 (6 colors * 4 quadrants).
 *   matched/pre-pop copies occupy 34..57.
 *
 * The cursor is no longer baked into block/background tiles.  Stock Mode 3
 * composites it through RAM tiles, so cursor-over-matched/garbage/empty states
 * automatically preserve the underlying graphics.
 */
#define BA_BLOCK_VARIANTS 4u
#define BA_BLOCK_COLORS 6u
#define BA_TILE_BLOCK_BASE 10u
#define BA_TILE_MATCH_BLOCK_BASE 34u

/* Startup glyphs now fit inside the original 128-tile table. */
#define BA_TILE_GLYPH_P 58u
#define BA_TILE_GLYPH_R 59u
#define BA_TILE_GLYPH_E 60u
#define BA_TILE_GLYPH_S 61u
#define BA_TILE_GLYPH_T 62u
#define BA_TILE_GLYPH_A 63u
#define BA_TILE_GLYPH_3 64u
#define BA_TILE_GLYPH_2 65u
#define BA_TILE_GLYPH_1 66u
#define BA_TILE_GLYPH_G 67u
#define BA_TILE_GLYPH_O 68u

/* Four bracket sprites per player form a 32x16 selection cursor. */
#define BA_TILE_CURSOR_SPRITE_UL 69u
#define BA_TILE_CURSOR_SPRITE_UR 70u
#define BA_TILE_CURSOR_SPRITE_BL 71u
#define BA_TILE_CURSOR_SPRITE_BR 72u

/* Additional title/menu glyphs. */
#define BA_TILE_GLYPH_B 73u
#define BA_TILE_GLYPH_C 74u
#define BA_TILE_GLYPH_I 75u
#define BA_TILE_GLYPH_K 76u
#define BA_TILE_GLYPH_L 77u
#define BA_TILE_GLYPH_N 78u
#define BA_TILE_GLYPH_U 79u
#define BA_TILE_GLYPH_V 80u
#define BA_TILE_GLYPH_Z 81u
#define BA_TILE_GLYPH_4 82u
#define BA_TILE_GLYPH_5 83u
#define BA_TILE_GLYPH_GT 84u
#define BA_TILE_GLYPH_F 85u
#define BA_TILE_GLYPH_W 86u
#define BA_TILE_GLYPH_Q 87u
#define BA_TILE_GLYPH_0 88u
#define BA_TILE_GLYPH_6 89u
#define BA_TILE_GLYPH_7 90u
#define BA_TILE_GLYPH_8 91u
#define BA_TILE_GLYPH_9 92u
#define BA_TILE_GARBAGE_COUNTER 93u
#define BA_TILE_GREY_GARBAGE_COUNTER 94u

/*
 * Split-scroll-only opaque cursor composites.  The custom renderer has a full
 * 8-bit ROM tile index, so compact ROM IDs can be
 * used without any per-scanline RAM-tile dispatch.
 */
#define BA_TILE_CURSOR_BLOCK_BASE 97u   /* 6 colors * 4 quadrant/corners */
#define BA_TILE_CURSOR_EMPTY_BASE 121u   /* 4 quadrant/corners */
#define BA_TILE_CURSOR_GARBAGE_BASE 125u /* 4 quadrant/corners */
#define BA_TILE_CURSOR_GREY_BASE 129u    /* 4 quadrant/corners */
#define BA_CURSOR_SPRITES_PER_PLAYER 4u
#define BA_BG_THEME_COUNT 8u
#if (BA_BG_THEME_COUNT & (BA_BG_THEME_COUNT - 1u)) != 0u
#error BA_BG_THEME_COUNT must remain a power of two for fast theme wrapping
#endif
/* Amoebax-derived backgrounds use four representative ROM tiles per theme.
 * Themes 0..3 occupy 133..148; themes 4..7 occupy 197..212. */
#define BA_TILE_BG_BASE 133u
#define BA_TILE_BG_EXTRA_BASE 197u
#define BA_BG_TILE(theme, quad) \
    (u8)((((theme) & 7u) < 4u ? \
        (BA_TILE_BG_BASE + (((theme) & 3u) * 4u)) : \
        (BA_TILE_BG_EXTRA_BASE + ((((theme) & 7u) - 4u) * 4u))) + ((quad) & 3u))

/* Full alternate 16x16 frame per color.  The alternate is intentionally
 * obvious (expression/symbol squash + highlight change), but only one stable
 * panel per field is animated at a time so redraw cost stays tiny. */
#define BA_TILE_ANIM_BLOCK_BASE 149u
#define BA_BLOCK_ANIM_TILE(color, variant) \
    (u8)(BA_TILE_ANIM_BLOCK_BASE + ((((color) & 7u) * 4u) + ((variant) & 3u)))

/* Dark copies of the six normal panel metatiles.  Logical row 0 is the
 * partially scrolling-in row and uses these until it is promoted to row 1. */
#define BA_TILE_INCOMING_BLOCK_BASE 173u
#define BA_BLOCK_INCOMING_TILE(color, variant) \
    (u8)(BA_TILE_INCOMING_BLOCK_BASE + ((((color) & 7u) * 4u) + ((variant) & 3u)))

#define BA_PANEL_IDLE_PERIOD_FRAMES 24u
#define BA_PANEL_IDLE_ACTIVE_FRAMES 8u

#define BA_CURSOR_SPRITE_COUNT 8u

#ifndef BA_MODE3_CURSOR_SPRITES
#define BA_MODE3_CURSOR_SPRITES 0
#endif

#define BA_BLOCK_QUAD_UL 0u
#define BA_BLOCK_QUAD_UR 1u
#define BA_BLOCK_QUAD_BL 2u
#define BA_BLOCK_QUAD_BR 3u

/* Backward-compatible aliases used by the particle code. */
#define BA_BLOCK_VARIANT_UL BA_BLOCK_QUAD_UL
#define BA_BLOCK_VARIANT_UR BA_BLOCK_QUAD_UR
#define BA_BLOCK_VARIANT_BL BA_BLOCK_QUAD_BL
#define BA_BLOCK_VARIANT_BR BA_BLOCK_QUAD_BR
#define BA_BLOCK_VARIANT_NORMAL BA_BLOCK_QUAD_UL

#define BA_BLOCK_TILE(color, variant) \
    (u8)(BA_TILE_BLOCK_BASE + ((((color) & 7u) * BA_BLOCK_VARIANTS) + ((variant) & 3u)))
#define BA_BLOCK_MATCH_TILE(color, variant) \
    (u8)(BA_TILE_MATCH_BLOCK_BASE + ((((color) & 7u) * BA_BLOCK_VARIANTS) + ((variant) & 3u)))

void BA_RenderInit(void);
void BA_RenderClear(void);
void BA_RenderSpawnPendingParticles(BA_Versus *vs);
void BA_RenderVersus(const BA_Versus *vs);
void BA_RenderUpdateCursorSprites(const BA_Versus *vs);
u8 BA_RenderCellTile(BA_Cell block);
u8 BA_RenderCellQuadTile(BA_Cell block, u8 quad);
u8 BA_RenderCellTileAt(const BA_Game *g, u8 x, u8 y);
u8 BA_RenderCellQuadTileAt(const BA_Game *g, u8 x, u8 y, u8 quad);
void BA_RenderCellMetaTilesAt(const BA_Game *g, u8 x, u8 y, u8 tiles[4]);
void BA_RenderSetIdleAnimCell(u8 field, const BA_Game *g, u8 x, u8 y, u8 active);
void BA_SpawnCellParticles(u8 field_x_tile, u8 field_y_tile, u8 cell_x, u8 cell_y, u8 color);
void BA_SpawnScrolledCellParticles(u8 field_x_tile, u8 field_y_tile, u8 cell_x, u8 cell_y, u8 scroll_px, u8 color);

#endif
