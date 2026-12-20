#include <assert.h>
#include <string.h>
#include "../ba_render.h"
#include "../ba_video.h"

int main(void)
{
    BA_Versus vs;
    u16 i;
    u8 logical_y;

    memset(&vs, 0, sizeof(vs));
    for (u8 bx = 0u; bx < BA_PLAY_COLS; bx++) {
        for (u8 by = 0u; by < BA_ROWS; by++) {
            vs.p1.board[bx][by] = BA_CELL_EMPTY;
            vs.p2.board[bx][by] = BA_CELL_EMPTY;
        }
    }
    /* First candidate is empty; updater must find the first real stable panel. */
    vs.p1.board[2][2] = (BA_Cell)2u;
    vs.p2.board[4][2] = (BA_Cell)3u;
    BA_RenderInit();
    BA_VideoInit();
    for (i = 0u; i < BA_FIELD_LOGICAL_SIZE; i++) {
        ba_video.shadow[0][i] = 0u;
        ba_video.shadow[1][i] = 0u;
    }

    vs.p1.ticks = 0u;
    vs.p2.ticks = 0u;
    BA_VideoUpdatePanelAnimation(&vs);
    assert(BA_RenderCellQuadTileAt(&vs.p1, 2u, 2u, BA_BLOCK_QUAD_UL) ==
        BA_BLOCK_ANIM_TILE(2u, BA_BLOCK_QUAD_UL));
    assert(BA_RenderCellQuadTileAt(&vs.p1, 2u, 2u, BA_BLOCK_QUAD_BR) ==
        BA_BLOCK_ANIM_TILE(2u, BA_BLOCK_QUAD_BR));
    logical_y = (u8)((BA_FIELD_LOGICAL_ROWS - 1u) - 2u);
    assert(ba_video.shadow[0][BA_VIDEO_SHADOW_INDEX(2u, logical_y)] == BA_VIDEO_SHADOW_INVALID);

    /* Ordinary animation frames do not invalidate additional cells. */
    for (i = 0u; i < BA_FIELD_LOGICAL_SIZE; i++) {
        ba_video.shadow[0][i] = 0u;
        ba_video.shadow[1][i] = 0u;
    }
    vs.p1.ticks = 1u;
    vs.p2.ticks = 1u;
    BA_VideoUpdatePanelAnimation(&vs);
    for (i = 0u; i < BA_FIELD_LOGICAL_SIZE; i++) {
        assert(ba_video.shadow[0][i] == 0u);
        assert(ba_video.shadow[1][i] == 0u);
    }

    /* Exit edge restores the same cells. */
    vs.p1.ticks = BA_PANEL_IDLE_ACTIVE_FRAMES;
    vs.p2.ticks = BA_PANEL_IDLE_ACTIVE_FRAMES;
    BA_VideoUpdatePanelAnimation(&vs);
    assert(BA_RenderCellQuadTileAt(&vs.p1, 2u, 2u, BA_BLOCK_QUAD_UL) ==
        BA_BLOCK_TILE(2u, BA_BLOCK_QUAD_UL));
    logical_y = (u8)((BA_FIELD_LOGICAL_ROWS - 1u) - 2u);
    assert(ba_video.shadow[0][BA_VIDEO_SHADOW_INDEX(2u, logical_y)] == BA_VIDEO_SHADOW_INVALID);
    logical_y = (u8)((BA_FIELD_LOGICAL_ROWS - 1u) - 2u);
    assert(ba_video.shadow[1][BA_VIDEO_SHADOW_INDEX(4u, logical_y)] == BA_VIDEO_SHADOW_INVALID);
    return 0;
}
