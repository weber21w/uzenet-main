/* Compact 16-byte frame table for worker animation frames 1..16 (bit 7 = SPR_FLIP_X, bits 0..4 = base tile) */
static const u8 k_frame_desc[16] PROGMEM = {
    0u, 0x80u, 4u, 0x84u,       /* UP, UP_PUSH */
    8u, 0x88u, 12u, 0x8Cu,      /* DOWN, DOWN_PUSH */
    16u, 20u, 24u, 28u,         /* LEFT, LEFT_PUSH */
    0x90u, 0x94u, 0x98u, 0x9Cu  /* RIGHT, RIGHT_PUSH */
};
#define SPRITESPERTILESET 32
