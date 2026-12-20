#include <assert.h>
#include "../ba_video.h"
#include "../ba_render.h"
#include "bg_test_helper.h"

extern u8 vram[];

static u8 tile(u8 x, u8 y)
{
    return vram[(u16)y * BA_SCREEN_TILES_W + x];
}

int main(void)
{
    u8 center_x = BA_FIELD_CENTER_GAP_X;
    u8 center_y = 8u;
    u8 field_x = BA_FIELD_P1_TILE_X;
    u8 field_y = BA_FIELD_TILE_Y;
    u8 expected_bg = ba_test_bg(2u, center_x, center_y);

    ClearVram();
    BA_VideoInit();
    BA_VideoSetGameplayBackground(2u);
    BA_VideoBeginGameplay();

    /* Stage is painted once, then opaque well rectangles cover it. */
    assert(tile(center_x, center_y) == expected_bg);
    assert(tile(field_x, field_y) == BA_TILE_EMPTY);
    /* The two edge tiles remain background-only safe gutters. */
    assert(tile(0u, field_y) == ba_test_bg(2u, 0u, field_y));
    assert(tile(29u, field_y) == ba_test_bg(2u, 29u, field_y));

    /* Static gameplay draw must never repaint either region afterward. */
    SetTile(center_x, center_y, BA_TILE_FRAME);
    SetTile(field_x, field_y, BA_TILE_FRAME);
    BA_VideoDrawGameplayStatic();
    assert(tile(center_x, center_y) == BA_TILE_FRAME);
    assert(tile(field_x, field_y) == BA_TILE_FRAME);
    return 0;
}
