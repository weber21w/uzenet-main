#include <assert.h>
#include <string.h>
#include "../stub/uzebox.h"
#include "../ba_game.h"
#include "../ba_render.h"
#include "../ba_video.h"

static BA_Cell make_case(u8 which, u8 color)
{
    color = (u8)(color % 6u);
    switch (which % 10u) {
    case 0u: return BA_CELL_EMPTY;
    case 1u: return BA_CELL_POPPED;
    case 2u: return (BA_Cell)(BA_CELL_SPECIAL_COLOR |
        (BA_CELL_SPECIAL_GARBAGE << BA_CELL_SPECIAL_SHIFT) |
        (17u << BA_CELL_GARBAGE_ID_SHIFT));
    case 3u: return (BA_Cell)(BA_CELL_SPECIAL_COLOR |
        (BA_CELL_SPECIAL_GRAY << BA_CELL_SPECIAL_SHIFT) |
        (9u << BA_CELL_GARBAGE_ID_SHIFT));
    case 4u: return (BA_Cell)color; /* stable */
    case 5u: return (BA_Cell)(color |
        (BA_CELL_STATE_FALLING << BA_CELL_STATE_SHIFT));
    case 6u: return (BA_Cell)(color |
        (BA_CELL_STATE_WAITING << BA_CELL_STATE_SHIFT) |
        (1u << BA_CELL_TIMER_SHIFT)); /* final-flash normal frame */
    case 7u: return (BA_Cell)(color |
        (BA_CELL_STATE_WAITING << BA_CELL_STATE_SHIFT) |
        (2u << BA_CELL_TIMER_SHIFT)); /* final-flash matched frame */
    case 8u: return (BA_Cell)(color |
        (BA_CELL_STATE_HANGING << BA_CELL_STATE_SHIFT) |
        ((BA_HANGTIME - 1u) << BA_CELL_TIMER_SHIFT));
    default: return (BA_Cell)(color |
        (BA_CELL_STATE_HANGING << BA_CELL_STATE_SHIFT) |
        (4u << BA_CELL_TIMER_SHIFT));
    }
}

static void fill_game(BA_Game *g, u8 bias)
{
    u8 x, y;
    memset(g, 0, sizeof(*g));
    for (x = 0u; x < BA_PLAY_COLS; x++) {
        for (y = 0u; y < BA_ROWS; y++) g->board[x][y] = BA_CELL_EMPTY;
        for (y = 0u; y < BA_FIELD_LOGICAL_ROWS; y++) {
            g->board[x][y] = make_case((u8)(x + y * BA_PLAY_COLS + bias),
                (u8)(x + y + bias));
        }
    }
    g->cursor_x = 2u;
    g->cursor_y = 4u;
}

static void check_field(u8 field, const BA_Game *g)
{
    u8 x, y;
    for (y = 0u; y < BA_FIELD_LOGICAL_ROWS; y++) {
        u8 logical_y = (u8)((BA_FIELD_LOGICAL_ROWS - 1u) - y);
        u8 ty = (u8)(logical_y << 1u);
        for (x = 0u; x < BA_PLAY_COLS; x++) {
            u8 expected[4];
            u8 tx = (u8)(x << 1u);
            BA_RenderCellMetaTilesAt(g, x, y, expected);
            assert(BA_VideoGetFieldTile(field, tx, ty) == expected[BA_BLOCK_QUAD_UL]);
            assert(BA_VideoGetFieldTile(field, (u8)(tx + 1u), ty) == expected[BA_BLOCK_QUAD_UR]);
            assert(BA_VideoGetFieldTile(field, tx, (u8)(ty + 1u)) == expected[BA_BLOCK_QUAD_BL]);
            assert(BA_VideoGetFieldTile(field, (u8)(tx + 1u), (u8)(ty + 1u)) == expected[BA_BLOCK_QUAD_BR]);
        }
    }
}

int main(void)
{
    BA_Versus vs;
    fill_game(&vs.p1, 0u);
    fill_game(&vs.p2, 3u);
    BA_RenderInit();
    BA_VideoInit();
    BA_VideoUseNormalVram(0u);
    BA_VideoInvalidateAllFields();
    BA_VideoRebuildFields(&vs);
    check_field(BA_FIELD_P1, &vs.p1);
    check_field(BA_FIELD_P2, &vs.p2);

    /* The video fast path and ba_render.c also keep separate lightweight idle
     * animation bookkeeping.  Drive both animation transitions through the
     * public frontend hook and prove their rendered results stay identical. */
    vs.p1.ticks = 0u;
    vs.p2.ticks = 0u;
    BA_VideoUpdatePanelAnimation(&vs);
    BA_VideoRebuildFields(&vs);
    check_field(BA_FIELD_P1, &vs.p1);
    check_field(BA_FIELD_P2, &vs.p2);

    vs.p1.ticks = BA_PANEL_IDLE_ACTIVE_FRAMES;
    vs.p2.ticks = BA_PANEL_IDLE_ACTIVE_FRAMES;
    BA_VideoUpdatePanelAnimation(&vs);
    BA_VideoRebuildFields(&vs);
    check_field(BA_FIELD_P1, &vs.p1);
    check_field(BA_FIELD_P2, &vs.p2);
    return 0;
}
