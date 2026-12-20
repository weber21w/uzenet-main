#include <assert.h>
#include <string.h>
#include "../ba_video.h"
#include "../ba_render.h"

extern u8 vram[];

static u8 tile(u8 x, u8 y)
{
    return vram[(u16)y * BA_SCREEN_TILES_W + x];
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
    const u8 scan_frames = (u8)(BA_ROWS - 1u - BA_VISIBLE_ROWS);

    memset(&vs, 0, sizeof(vs));
    ClearVram();
    BA_VideoInit();
    BA_VideoBeginGameplay();

    /* First complete empty scan establishes the sleeping zero-counter state. */
    for (i = 0u; i < scan_frames; i++) BA_VideoDrawTopStatus(&vs);
    assert(tile(1u, 1u) == BA_TILE_GARBAGE_COUNTER);
    assert(tile(3u, 1u) == BA_TILE_GLYPH_0);

    /* A newly accepted object changes the delivery serial and must wake the
     * scanner immediately even after any number of otherwise idle frames. */
    for (i = 0u; i < 20u; i++) BA_VideoDrawTopStatus(&vs);
    for (x = 0u; x < BA_PLAY_COLS; x++) {
        vs.p1.board[x][BA_VISIBLE_ROWS] = make_garbage(1u, 1u);
    }
    vs.p1.next_garbage_number++;
    for (i = 0u; i < scan_frames; i++) BA_VideoDrawTopStatus(&vs);
    assert(tile(1u, 1u) == BA_TILE_GREY_GARBAGE_COUNTER);
    assert(tile(3u, 1u) == BA_TILE_GLYPH_1);

    /* While nonzero the scan remains active, so removing the staged object is
     * detected without needing another delivery-serial change. */
    for (x = 0u; x < BA_PLAY_COLS; x++) vs.p1.board[x][BA_VISIBLE_ROWS] = BA_CELL_EMPTY;
    for (i = 0u; i < scan_frames; i++) BA_VideoDrawTopStatus(&vs);
    assert(tile(1u, 1u) == BA_TILE_GARBAGE_COUNTER);
    assert(tile(3u, 1u) == BA_TILE_GLYPH_0);
    return 0;
}
