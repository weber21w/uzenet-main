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
    g->game_over = 1u; /* Keep cursor art out of this source-row test. */
}

int main(void)
{
    BA_Versus vs;
    u16 key;
    u8 source_y;

    memset(&vs, 0, sizeof(vs));
    clear_game(&vs.p1);
    clear_game(&vs.p2);
    BA_VideoInit();
    BA_VideoUseNormalVram(0u);
    BA_VideoSetScroll(BA_FIELD_P1, 5u);
    BA_VideoSetScroll(BA_FIELD_P2, 11u);
    BA_VideoPrepareFrame();
    BA_VideoRebuildFields(&vs);

    assert(ba_video.start_row[BA_FIELD_P1] == 0u);
    assert(ba_video.fine_y[BA_FIELD_P1] == 5u);
    assert(ba_video.visible_rows_left[BA_FIELD_P1] == 24u);
    assert(ba_video.start_row[BA_FIELD_P2] == 1u);
    assert(ba_video.fine_y[BA_FIELD_P2] == 3u);
    assert(ba_video.visible_rows_left[BA_FIELD_P2] == 23u);

    /* P1 x=16 px => local tile 1.  y=field+20, upward bias 3: (20+5+3)>>3 == 3. */
    key = BA_VideoParticleDrawKeyQ4((s16)(16u << 4u),
        (s16)((BA_FIELD_DEFAULT_START + 20u) << 4u), -16);
    assert((key & 0x8000u) != 0u);
    source_y = (u8)((key >> 4u) & 0x1fu);
    assert(source_y == 3u);
    assert((key & 0x0fu) == 1u);

    assert(BA_VideoSetParticleTileQ4((s16)(16u << 4u),
        (s16)((BA_FIELD_DEFAULT_START + 20u) << 4u), -16, 99u) == key);
    assert(BA_VideoGetFieldTile(BA_FIELD_P1, 1u, source_y) == 99u);

    /* Exact-source invalidation restores the dirty tile even if fine scroll changes. */
    BA_VideoSetScroll(BA_FIELD_P1, 13u);
    BA_VideoInvalidateParticleDrawKey(key);
    BA_VideoRebuildFields(&vs);
    assert(BA_VideoGetFieldTile(BA_FIELD_P1, 1u, source_y) == BA_TILE_EMPTY);

    /* Restore also decodes the original source row rather than current screen mapping. */
    vs.p1.board[0u][11u] = (BA_Cell)2u; /* source tile row 3 => logical row1 => board row11 */
    BA_VideoInvalidateAllFields();
    BA_VideoRebuildFields(&vs);
    (void)BA_VideoSetParticleTileQ4((s16)(16u << 4u),
        (s16)((BA_FIELD_DEFAULT_START + 20u) << 4u), -16, 99u);
    BA_VideoRestoreParticleTile(&vs, key);
    assert(BA_VideoGetFieldTile(BA_FIELD_P1, 1u, source_y) == BA_BLOCK_TILE(2u, BA_BLOCK_QUAD_BR));
    return 0;
}
