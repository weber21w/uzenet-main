#ifndef BA_VIDEO_FAST_TABLE_H
#define BA_VIDEO_FAST_TABLE_H
#include <avr/pgmspace.h>
/* slot 0..35 -> bits 0..2 x (0..5), bits 3..5 row offset (0..5). */
static const u8 ba_anim_slot_xy_lut[36] PROGMEM = {
 0u,1u,2u,3u,4u,5u, 8u,9u,10u,11u,12u,13u,
 16u,17u,18u,19u,20u,21u, 24u,25u,26u,27u,28u,29u,
 32u,33u,34u,35u,36u,37u, 40u,41u,42u,43u,44u,45u
};
#endif
