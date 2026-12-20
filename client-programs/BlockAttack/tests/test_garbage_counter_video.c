#include <assert.h>
#include <string.h>
#include "../ba_video.h"
#include "../ba_render.h"
#include "bg_test_helper.h"

extern u8 vram[];

static u8 tile(u8 x, u8 y)
{
    return vram[(u16)y * BA_SCREEN_TILES_W + x];
}

static u8 bg(u8 x, u8 y)
{
	return ba_test_bg(0u, x, y);
}

static BA_Cell make_garbage(u8 gray, u16 id)
{
    u8 special = gray ? BA_CELL_SPECIAL_GRAY : BA_CELL_SPECIAL_GARBAGE;
    return (BA_Cell)(BA_CELL_SPECIAL_COLOR |
        ((BA_Cell)special << BA_CELL_SPECIAL_SHIFT) |
        ((BA_Cell)id << BA_CELL_GARBAGE_ID_SHIFT));
}

int main(void)
{
    BA_Versus vs;
    u8 x;
    u8 i;

    memset(&vs, 0, sizeof(vs));
    ClearVram();
    BA_VideoInit();
    BA_VideoBeginGameplay();

    /* Six staged gray cells are one incoming-row equivalent for P1. */
    for (x = 0u; x < BA_PLAY_COLS; x++) {
        vs.p1.board[x][BA_VISIBLE_ROWS] = make_garbage(1u, 20u);
    }

    /* P1 has a blocked 6x12 outgoing item, therefore P2 has 12 rows pending. */
    vs.p1.send_count = 1u;
    vs.p1.send_queue[0].grey = 0u;
    vs.p1.send_queue[0].width = 6u;
    vs.p1.send_queue[0].height = 12u;

    /* The counter is explicit even before the first incremental scan finishes. */
    BA_VideoDrawTopStatus(&vs);
    assert(tile(0u, 1u) == bg(0u, 1u));
    assert(tile(1u, 1u) == BA_TILE_GARBAGE_COUNTER);
    assert(tile(2u, 1u) == bg(2u, 1u));
    assert(tile(3u, 1u) == BA_TILE_GLYPH_0);
    assert(tile(26u, 1u) == bg(26u, 1u));
    assert(tile(27u, 1u) == BA_TILE_GLYPH_0);
    assert(tile(28u, 1u) == BA_TILE_GARBAGE_COUNTER);
    assert(tile(29u, 1u) == bg(29u, 1u));

    /* Finish one complete rows 12..28 scan.  One row was already scanned above. */
    for (i = 1u; i < (u8)(BA_ROWS - 1u - BA_VISIBLE_ROWS); i++) {
        BA_VideoDrawTopStatus(&vs);
    }

    assert(tile(0u, 1u) == bg(0u, 1u));
    assert(tile(1u, 1u) == BA_TILE_GREY_GARBAGE_COUNTER);
    assert(tile(2u, 1u) == bg(2u, 1u));
    assert(tile(3u, 1u) == BA_TILE_GLYPH_1);

    assert(tile(26u, 1u) == BA_TILE_GLYPH_1);
    assert(tile(27u, 1u) == BA_TILE_GLYPH_2);
    assert(tile(28u, 1u) == BA_TILE_GARBAGE_COUNTER);
    assert(tile(29u, 1u) == bg(29u, 1u));
    return 0;
}
