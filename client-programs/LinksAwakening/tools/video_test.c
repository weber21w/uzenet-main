/*
 * video_test.c - Video Mode 14 hardware/emulator test
 *
 * Exercises:
 *   - 32x32 scrolling background map
 *   - coarse horizontal scrolling and 1-pixel vertical scrolling
 *   - automatic 8x8 sprites
 *   - automatic 16x16 metasprites
 *   - left/right/top/bottom sprite clipping
 *   - X/Y sprite flipping
 *   - inline 1bpp sprite masks
 *
 * Controls:
 *   D-pad          Move the selected sprite, including partly off-screen
 *   SELECT+D-pad   Scroll the background (X by 8 pixels, Y by 1 pixel)
 *   A              Select 8x8 / 16x16 sprite
 *   B              Toggle X flip on the selected sprite
 *   X              Toggle Y flip on the selected sprite
 *   Y              Toggle the selected sprite on/off
 *   START          Reset sprites and scrolling
 */

#include <avr/pgmspace.h>
#include <uzebox.h>

#ifndef VM14_TEST_CROP_LINES
#define VM14_TEST_CROP_LINES 0
#endif

#define VM14_PACK4(a,b,c,d) \
    ((((a) & 3U) << 6) | (((b) & 3U) << 4) | (((c) & 3U) << 2) | ((d) & 3U))

#define VM14_TEST_SCREEN_W (SCREEN_TILES_H * TILE_WIDTH)
#define VM14_TEST_SCREEN_H (SCREEN_TILES_V * TILE_HEIGHT)
#define VM14_TEST_SPRITE_COUNT 2

/* Background tiles. Distinct row/column structure makes scrolling obvious. */
const u8 Vm14TestBgTiles[] PROGMEM = {
    /* tile 0: solid color 1 */
    VM14_PACK4(1,1,1,1), VM14_PACK4(1,1,1,1),
    VM14_PACK4(1,1,1,1), VM14_PACK4(1,1,1,1),
    VM14_PACK4(1,1,1,1), VM14_PACK4(1,1,1,1),
    VM14_PACK4(1,1,1,1), VM14_PACK4(1,1,1,1),
    VM14_PACK4(1,1,1,1), VM14_PACK4(1,1,1,1),
    VM14_PACK4(1,1,1,1), VM14_PACK4(1,1,1,1),
    VM14_PACK4(1,1,1,1), VM14_PACK4(1,1,1,1),
    VM14_PACK4(1,1,1,1), VM14_PACK4(1,1,1,1),

    /* tile 1: checker */
    VM14_PACK4(2,3,2,3), VM14_PACK4(2,3,2,3),
    VM14_PACK4(3,2,3,2), VM14_PACK4(3,2,3,2),
    VM14_PACK4(2,3,2,3), VM14_PACK4(2,3,2,3),
    VM14_PACK4(3,2,3,2), VM14_PACK4(3,2,3,2),
    VM14_PACK4(2,3,2,3), VM14_PACK4(2,3,2,3),
    VM14_PACK4(3,2,3,2), VM14_PACK4(3,2,3,2),
    VM14_PACK4(2,3,2,3), VM14_PACK4(2,3,2,3),
    VM14_PACK4(3,2,3,2), VM14_PACK4(3,2,3,2),

    /* tile 2: vertical bars */
    VM14_PACK4(0,0,3,3), VM14_PACK4(0,0,3,3),
    VM14_PACK4(0,0,3,3), VM14_PACK4(0,0,3,3),
    VM14_PACK4(0,0,3,3), VM14_PACK4(0,0,3,3),
    VM14_PACK4(0,0,3,3), VM14_PACK4(0,0,3,3),
    VM14_PACK4(0,0,3,3), VM14_PACK4(0,0,3,3),
    VM14_PACK4(0,0,3,3), VM14_PACK4(0,0,3,3),
    VM14_PACK4(0,0,3,3), VM14_PACK4(0,0,3,3),
    VM14_PACK4(0,0,3,3), VM14_PACK4(0,0,3,3),
};

/*
 * Sprite ROM bank.
 * Tile 0 is the 8x8 test sprite.
 * Tiles 1..4 are the four quadrants of the 16x16 test metasprite.
 * Every tile is 16 bytes color + 8 bytes inline mask when that feature is on.
 */
const u8 Vm14TestSpriteTiles[] PROGMEM = {
    /* tile 0: round 8x8 sprite */
    VM14_PACK4(0,0,1,1), VM14_PACK4(1,1,0,0),
    VM14_PACK4(0,1,2,2), VM14_PACK4(2,2,1,0),
    VM14_PACK4(1,2,2,2), VM14_PACK4(2,2,2,1),
    VM14_PACK4(1,2,2,3), VM14_PACK4(3,2,2,1),
    VM14_PACK4(1,2,2,3), VM14_PACK4(3,2,2,1),
    VM14_PACK4(1,2,2,2), VM14_PACK4(2,2,2,1),
    VM14_PACK4(0,1,2,2), VM14_PACK4(2,2,1,0),
    VM14_PACK4(0,0,1,1), VM14_PACK4(1,1,0,0),
#if (VM14_SPRITE_INLINE_MASK != 0)
    0x3c,0x7e,0xff,0xff,0xff,0xff,0x7e,0x3c,
#endif

    /* tile 1: 16x16 top-left quadrant */
    VM14_PACK4(1,1,1,1), VM14_PACK4(1,1,1,1),
    VM14_PACK4(1,2,2,2), VM14_PACK4(2,2,2,2),
    VM14_PACK4(1,2,3,3), VM14_PACK4(3,3,3,3),
    VM14_PACK4(1,2,3,1), VM14_PACK4(1,1,1,1),
    VM14_PACK4(1,2,3,1), VM14_PACK4(2,2,2,2),
    VM14_PACK4(1,2,3,1), VM14_PACK4(2,3,3,3),
    VM14_PACK4(1,2,3,1), VM14_PACK4(2,3,1,1),
    VM14_PACK4(1,2,3,1), VM14_PACK4(2,3,1,2),
#if (VM14_SPRITE_INLINE_MASK != 0)
    0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
#endif

    /* tile 2: top-right */
    VM14_PACK4(2,2,2,2), VM14_PACK4(2,2,2,2),
    VM14_PACK4(2,2,2,2), VM14_PACK4(2,2,2,3),
    VM14_PACK4(3,3,3,3), VM14_PACK4(3,3,3,3),
    VM14_PACK4(1,1,1,1), VM14_PACK4(1,1,3,3),
    VM14_PACK4(2,2,2,2), VM14_PACK4(2,2,3,3),
    VM14_PACK4(3,3,3,3), VM14_PACK4(3,3,3,3),
    VM14_PACK4(1,1,1,1), VM14_PACK4(1,1,3,3),
    VM14_PACK4(2,2,2,2), VM14_PACK4(2,2,3,3),
#if (VM14_SPRITE_INLINE_MASK != 0)
    0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
#endif

    /* tile 3: bottom-left */
    VM14_PACK4(1,2,3,1), VM14_PACK4(2,3,1,2),
    VM14_PACK4(1,2,3,1), VM14_PACK4(2,3,1,2),
    VM14_PACK4(1,2,3,1), VM14_PACK4(2,3,1,2),
    VM14_PACK4(1,2,3,1), VM14_PACK4(2,3,1,2),
    VM14_PACK4(1,2,3,3), VM14_PACK4(3,3,3,3),
    VM14_PACK4(1,2,2,2), VM14_PACK4(2,2,2,2),
    VM14_PACK4(1,1,1,1), VM14_PACK4(1,1,1,1),
    VM14_PACK4(3,3,3,3), VM14_PACK4(3,3,3,3),
#if (VM14_SPRITE_INLINE_MASK != 0)
    0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
#endif

    /* tile 4: bottom-right */
    VM14_PACK4(2,2,2,2), VM14_PACK4(2,2,3,3),
    VM14_PACK4(1,1,1,1), VM14_PACK4(1,1,3,3),
    VM14_PACK4(2,2,2,2), VM14_PACK4(2,2,3,3),
    VM14_PACK4(3,3,3,3), VM14_PACK4(3,3,3,3),
    VM14_PACK4(3,3,3,3), VM14_PACK4(3,3,3,3),
    VM14_PACK4(2,2,2,2), VM14_PACK4(2,2,2,2),
    VM14_PACK4(1,1,1,1), VM14_PACK4(1,1,1,1),
    VM14_PACK4(3,3,3,3), VM14_PACK4(3,3,3,3),
#if (VM14_SPRITE_INLINE_MASK != 0)
    0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
#endif
};

static s16 testSpriteX[VM14_TEST_SPRITE_COUNT];
static s16 testSpriteY[VM14_TEST_SPRITE_COUNT];
static u8 selectedSprite;

static void Vm14TestFillMap(void)
{
    u8 x;
    u8 y;

    for (y = 0; y < VRAM_TILES_V; y++){
        for (x = 0; x < VRAM_TILES_H; x++){
            u8 tile;

            /* Large checker blocks plus periodic bar tiles make wrapping clear. */
            if (((x & 7U) == 0U) || ((y & 7U) == 0U)){
                tile = 2U;
            }else{
                tile = (u8)(((x >> 1) ^ (y >> 1)) & 1U);
            }
            SetTile(x, y, tile);
        }
    }
}

static void Vm14TestApplySpritePosition(u8 index)
{
#if (SPRITES_AUTO_PROCESS != 0)
    sprites[index].x = (u8)testSpriteX[index];
    sprites[index].y = (u8)testSpriteY[index];
#else
    (void)index;
#endif
}

static void Vm14TestReset(void)
{
#if (SCROLLING != 0)
    SetScrolling(0, 0);
    Screen.scrollHeight = VRAM_TILES_V;
#endif

#if (SPRITES_AUTO_PROCESS != 0)
    {
        u8 i;
        for (i = 0; i < MAX_SPRITES; i++){
            sprites[i].x = 200U;
            sprites[i].y = 200U;
            sprites[i].tileIndex = 0U;
            sprites[i].flags = SPRITE_OFF;
        }
    }

    testSpriteX[0] = 48;
    testSpriteY[0] = 48;
    testSpriteX[1] = 96;
    testSpriteY[1] = 72;

    sprites[0].tileIndex = 0U;
    sprites[0].flags = SPRITE_BANK0 | SPRITE_SIZE_8;
    sprites[1].tileIndex = 1U;
    sprites[1].flags = SPRITE_BANK0 | SPRITE_SIZE_16;

    Vm14TestApplySpritePosition(0U);
    Vm14TestApplySpritePosition(1U);
    SetSpriteVisibility(true);
#endif

    selectedSprite = 0U;
}

static void Vm14TestScrollMap(u16 joy)
{
#if (SCROLLING != 0)
    if (joy & BTN_LEFT){  Scroll(-8, 0); }
    if (joy & BTN_RIGHT){ Scroll( 8, 0); }
    if (joy & BTN_UP){    Scroll( 0,-1); }
    if (joy & BTN_DOWN){  Scroll( 0, 1); }
#else
    (void)joy;
#endif
}

static void Vm14TestMoveSelected(u16 joy)
{
#if (SPRITES_AUTO_PROCESS != 0)
    s16 minX;
    s16 minY;
    s16 maxX = (s16)VM14_TEST_SCREEN_W - 1;
    s16 maxY = (s16)VM14_TEST_SCREEN_H - 1;
    u8 extent = ((sprites[selectedSprite].flags & SPRITE_SIZE_16) != 0U) ? 16U : 8U;

    minX = (s16)(1 - (s16)extent);
    minY = (s16)(1 - (s16)extent);

    if ((joy & BTN_LEFT) && (testSpriteX[selectedSprite] > minX)){  testSpriteX[selectedSprite]--; }
    if ((joy & BTN_RIGHT) && (testSpriteX[selectedSprite] < maxX)){ testSpriteX[selectedSprite]++; }
    if ((joy & BTN_UP) && (testSpriteY[selectedSprite] > minY)){    testSpriteY[selectedSprite]--; }
    if ((joy & BTN_DOWN) && (testSpriteY[selectedSprite] < maxY)){  testSpriteY[selectedSprite]++; }

    Vm14TestApplySpritePosition(selectedSprite);
#else
    (void)joy;
#endif
}

static void Vm14TestHandleButtons(u16 pressed)
{
#if (SPRITES_AUTO_PROCESS != 0)
    if (pressed & BTN_A){
        selectedSprite ^= 1U;
    }
    if (pressed & BTN_B){
        sprites[selectedSprite].flags ^= SPRITE_FLIP_X;
    }
    if (pressed & BTN_X){
        sprites[selectedSprite].flags ^= SPRITE_FLIP_Y;
    }
    if (pressed & BTN_Y){
        sprites[selectedSprite].flags ^= SPRITE_OFF;
    }
#else
    (void)pressed;
#endif
}

int main(void)
{
    u16 joy;
    u16 previousJoy = 0U;

#if (VM14_TEST_CROP_LINES != 0)
    SetRenderingParameters(FIRST_RENDER_LINE, VM14_TEST_CROP_LINES);
#endif

    SetTileTable((const char *)Vm14TestBgTiles);
    ClearVram();
    Vm14TestFillMap();

#if (SPRITES_AUTO_PROCESS != 0)
    SetSpritesTileBank(0U, (const char *)Vm14TestSpriteTiles);
#endif

    Vm14TestReset();

    while (1){
        u16 pressed;

        joy = ReadJoypad(0);
        pressed = (u16)(joy & (u16)~previousJoy);
        previousJoy = joy;

        if (pressed & BTN_START){
            Vm14TestReset();
        }else{
            Vm14TestHandleButtons(pressed);

            if (joy & BTN_SELECT){
                Vm14TestScrollMap(joy);
            }else{
                Vm14TestMoveSelected(joy);
            }
        }

        WaitVsync(1);
    }

    return 0;
}
