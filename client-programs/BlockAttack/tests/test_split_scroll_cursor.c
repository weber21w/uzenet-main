#include <assert.h>
#include <string.h>
#include "../stub/uzebox.h"
#include "../ba_game.h"
#include "../ba_render.h"
#include "../ba_video.h"

static void clear_game(BA_Game *g)
{
    u8 x, y;
    memset(g, 0, sizeof(*g));
    for (x = 0u; x < BA_PLAY_COLS; x++) {
        for (y = 0u; y < BA_ROWS; y++) g->board[x][y] = BA_CELL_EMPTY;
    }
}

int main(void)
{
    BA_Versus vs;
    u8 logical_y;
    u8 ty;

    memset(&vs, 0, sizeof(vs));
    clear_game(&vs.p1);
    clear_game(&vs.p2);
    BA_VideoInit();
    BA_VideoUseNormalVram(0u);

    vs.p1.cursor_x = 1u;
    vs.p1.cursor_y = 2u;
    BA_VideoRebuildFields(&vs);

    logical_y = (u8)((BA_VISIBLE_ROWS - 1u) - vs.p1.cursor_y);
    ty = (u8)(logical_y * 2u);
    assert(BA_VideoGetFieldTile(BA_FIELD_P1, 2u, ty) == (u8)(BA_TILE_CURSOR_EMPTY_BASE + BA_BLOCK_QUAD_UL));
    assert(BA_VideoGetFieldTile(BA_FIELD_P1, 2u, (u8)(ty + 1u)) == (u8)(BA_TILE_CURSOR_EMPTY_BASE + BA_BLOCK_QUAD_BL));
    assert(BA_VideoGetFieldTile(BA_FIELD_P1, 5u, ty) == (u8)(BA_TILE_CURSOR_EMPTY_BASE + BA_BLOCK_QUAD_UR));
    assert(BA_VideoGetFieldTile(BA_FIELD_P1, 5u, (u8)(ty + 1u)) == (u8)(BA_TILE_CURSOR_EMPTY_BASE + BA_BLOCK_QUAD_BR));
    assert(BA_VideoGetFieldTile(BA_FIELD_P1, 3u, ty) == BA_TILE_EMPTY);
    assert(BA_VideoGetFieldTile(BA_FIELD_P1, 4u, ty) == BA_TILE_EMPTY);

    /* Moving one cell makes the overlapping old-right/new-left cell redraw in its new role. */
    vs.p1.cursor_x = 2u;
    BA_VideoRebuildFields(&vs);
    assert(BA_VideoGetFieldTile(BA_FIELD_P1, 2u, ty) == BA_TILE_EMPTY);
    assert(BA_VideoGetFieldTile(BA_FIELD_P1, 5u, ty) == BA_TILE_EMPTY);
    assert(BA_VideoGetFieldTile(BA_FIELD_P1, 4u, ty) == (u8)(BA_TILE_CURSOR_EMPTY_BASE + BA_BLOCK_QUAD_UL));
    assert(BA_VideoGetFieldTile(BA_FIELD_P1, 7u, ty) == (u8)(BA_TILE_CURSOR_EMPTY_BASE + BA_BLOCK_QUAD_UR));

    /* The bracket uses composited variants for colored and both garbage types. */
    vs.p1.board[2u][3u] = (BA_Cell)3u;
    vs.p1.board[3u][3u] = (BA_Cell)(BA_CELL_SPECIAL_COLOR | (BA_CELL_SPECIAL_GARBAGE << BA_CELL_SPECIAL_SHIFT) | (10u << BA_CELL_GARBAGE_ID_SHIFT));
    BA_VideoInvalidateAllFields();
    BA_VideoRebuildFields(&vs);
    assert(BA_VideoGetFieldTile(BA_FIELD_P1, 4u, ty) == (u8)(BA_TILE_CURSOR_BLOCK_BASE + 3u * 4u + BA_BLOCK_QUAD_UL));
    assert(BA_VideoGetFieldTile(BA_FIELD_P1, 7u, ty) == (u8)(BA_TILE_CURSOR_GARBAGE_BASE + BA_BLOCK_QUAD_UR));

    return 0;
}
