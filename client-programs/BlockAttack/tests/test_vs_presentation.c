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

int main(void)
{
    BA_Versus vs;

    memset(&vs, 0, sizeof(vs));
    ClearVram();
    BA_VideoInit();
    BA_VideoBeginGameplay();

    /* Tower height no longer draws red/green meter tiles over the stage art. */
    vs.p1.tower_height = (u8)(BA_VISIBLE_ROWS - 1u);
    vs.p2.tower_height = (u8)(BA_VISIBLE_ROWS - 1u);
    vs.p1.ticks = 8u;
    BA_VideoDrawTopStatus(&vs);
    BA_VideoDrawCenterStatus(&vs);
    assert(tile(BA_FIELD_P1_TILE_X, 0u) == ba_test_bg(0u, BA_FIELD_P1_TILE_X, 0u));
    assert(tile(BA_FIELD_P2_TILE_X, 0u) == ba_test_bg(0u, BA_FIELD_P2_TILE_X, 0u));
    assert(tile(BA_FIELD_CENTER_GAP_X, 10u) == ba_test_bg(0u, BA_FIELD_CENTER_GAP_X, 10u));
    assert(tile((u8)(BA_FIELD_CENTER_GAP_X + BA_FIELD_CENTER_GAP_W - 1u), 10u) ==
        ba_test_bg(0u, (u8)(BA_FIELD_CENTER_GAP_X + BA_FIELD_CENTER_GAP_W - 1u), 10u));

    /* A sender-side item is visible immediately and blinks faster as its packed
     * delay progresses through the attack/telegraph/drop pipeline. */
    vs.p2.send_count = 1u;
    vs.p2.send_queue[0].grey = 0u;
    vs.p2.send_queue[0].width = 6u;
    vs.p2.send_queue[0].height = 1u;
    BA_GarbageSetDelay(&vs.p2.send_queue[0], 100u);
    vs.p1.ticks = 16u; /* slow first-stage blink is ON */
    BA_VideoDrawTopStatus(&vs);
    assert(tile(1u, 1u) == BA_TILE_WAIT);

    vs.p2.send_count = 0u;
    BA_VideoDrawTopStatus(&vs);
    assert(tile(1u, 1u) == BA_TILE_GARBAGE_COUNTER);

    return 0;
}
