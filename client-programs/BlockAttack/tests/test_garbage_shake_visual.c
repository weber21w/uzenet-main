#include <assert.h>
#include "../ba_video.h"

int main(void)
{
    u8 base;
    BA_VideoInit();

    BA_VideoSetScrollFromPixels(BA_FIELD_P1, 25u);
    base = ba_video.scroll[BA_FIELD_P1];
    BA_VideoApplyGarbageShake(BA_FIELD_P1, BA_GARBAGE_SHAKE_1_TO_4_FRAMES, 0u);
    assert(ba_video.scroll[BA_FIELD_P1] == (u8)(base + 1u));

    BA_VideoSetScrollFromPixels(BA_FIELD_P1, 25u);
    base = ba_video.scroll[BA_FIELD_P1];
    BA_VideoApplyGarbageShake(BA_FIELD_P1, BA_GARBAGE_SHAKE_12_TO_23_FRAMES, 0u);
    assert(ba_video.scroll[BA_FIELD_P1] == (u8)(base + 2u));

    BA_VideoSetScrollFromPixels(BA_FIELD_P1, 25u);
    base = ba_video.scroll[BA_FIELD_P1];
    BA_VideoApplyGarbageShake(BA_FIELD_P1, BA_GARBAGE_SHAKE_12_TO_23_FRAMES, 2u);
    assert(ba_video.scroll[BA_FIELD_P1] == (u8)(base - 2u));
    return 0;
}
