#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include "gw_display.h"
#include "videoModeGW.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* Four biome-themed 16-color RGB332 (BBGGGRRR) palettes:
 *  0: Meadow Isles  (FBM_NOISE) - blue sky, lush grass, warm dirt, ocean
 *  1: Magma Cavern  (CAVE_CA)   - dark cavern, scorched crust, obsidian, lava
 *  2: Frost Crags   (VORONOI)   - twilight sky, snow ice, glacial blue, frigid sea
 *  3: Iron Bunker   (BSP_ROOMS) - dusk sky, steel plates, dark iron, toxic water */
static const uint8_t gw_palettes[4][16] PROGMEM = {
    { /* 0: Meadow Isles */
        0xE1, /* 0  Sky Top   */
        0x00, /* 1  Black     */
        0xFF, /* 2  White     */
        0xDF, /* 3  Grub Pink */
        0x07, /* 4  Red       */
        0x27, /* 5  Orange    */
        0x3F, /* 6  Yellow    */
        0xB6, /* 7  Steel     */
        0x3A, /* 8  Grass Top */
        0x1C, /* 9  Dirt Mid  */
        0x0A, /* 10 Dirt Deep */
        0x18, /* 11 Grass Dark*/
        0xFA, /* 12 Sky Mid   */
        0xF0, /* 13 Water     */
        0xC8, /* 14 Team Blue */
        0x38  /* 15 Team Green*/
    },
    { /* 1: Magma Cavern */
        0x01, /* 0  Cave Dark */
        0x00, /* 1  Black     */
        0xFF, /* 2  White     */
        0xDF, /* 3  Grub Pink */
        0x07, /* 4  Red       */
        0x27, /* 5  Orange    */
        0x3F, /* 6  Yellow    */
        0xB6, /* 7  Steel     */
        0x16, /* 8  Magma Rim */
        0x13, /* 9  Basalt Mid*/
        0x09, /* 10 Obsidian  */
        0x24, /* 11 Ash Gray  */
        0x42, /* 12 Cave Haze */
        0x1F, /* 13 Lava Pool */
        0xE1, /* 14 Team Blue */
        0x38  /* 15 Team Green*/
    },
    { /* 2: Frost Crags */
        0x80, /* 0  Night Sky */
        0x00, /* 1  Black     */
        0xFF, /* 2  White     */
        0xDF, /* 3  Grub Pink */
        0x07, /* 4  Red       */
        0x27, /* 5  Orange    */
        0x3F, /* 6  Yellow    */
        0xB6, /* 7  Steel     */
        0xFE, /* 8  Snow Cap  */
        0xF1, /* 9  Ice Mid   */
        0x90, /* 10 Deep Ice  */
        0xD8, /* 11 Frost Rim */
        0xC9, /* 12 Twilight  */
        0xE8, /* 13 Arctic Sea*/
        0xC0, /* 14 Team Blue */
        0x38  /* 15 Team Green*/
    },
    { /* 3: Iron Bunker */
        0x48, /* 0  Dusk Sky  */
        0x00, /* 1  Black     */
        0xFF, /* 2  White     */
        0xDF, /* 3  Grub Pink */
        0x07, /* 4  Red       */
        0x27, /* 5  Orange    */
        0x3F, /* 6  Yellow    */
        0xB6, /* 7  Steel     */
        0x92, /* 8  Plate Top */
        0x52, /* 9  Iron Mid  */
        0x24, /* 10 Dark Iron */
        0x15, /* 11 Rust Trim */
        0x9A, /* 12 Dusk Haze */
        0x78, /* 13 Toxic Sea */
        0xE1, /* 14 Team Blue */
        0x38  /* 15 Team Green*/
    }
};

void gw_video_set_theme(uint8_t theme_id) {
    theme_id &= 3u;
    uint8_t p[16];
    for (uint8_t i = 0; i < 16; i++) {
        p[i] = pgm_read_byte(&gw_palettes[theme_id][i]);
    }
    for (uint16_t b = 0; b < 256; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void gw_video_set_color(uint8_t idx, uint8_t bbgggrrr) {
    idx &= 0x0Fu;
    for (uint8_t other = 0; other < 16; other++) {
        coleco_pal_hi[(uint8_t)((idx << 4) | other)] = bbgggrrr;
        coleco_pal_lo[(uint8_t)((other << 4) | idx)] = bbgggrrr;
    }
}

void gw_video_set_cam(int16_t cam_x_px, int16_t cam_y_px) {
    if (cam_x_px < 0) cam_x_px = 0;
    if (cam_x_px > GW_MAX_CAM_X) cam_x_px = GW_MAX_CAM_X;
    if (cam_y_px < 0) cam_y_px = 0;
    if (cam_y_px > GW_MAX_CAM_Y) cam_y_px = GW_MAX_CAM_Y;
    uint8_t cx_b = (uint8_t)((uint16_t)cam_x_px >> 1);
    uint8_t cy   = (uint8_t)cam_y_px;
    uint16_t addr = (uint16_t)(GW_FIELD_ADDR + (uint16_t)cy * GW_WORLD_STRIDE + cx_b);
    uint8_t sreg = SREG;
    cli();
    gw_cam_x_bytes = cx_b;
    gw_cam_y = cy;
    gw_cam_addr_lo = (uint8_t)(addr & 0xFFu);
    gw_cam_addr_hi = (uint8_t)(addr >> 8);
    SREG = sreg;
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    gw_video_set_cam(136, 40);
    gw_video_set_theme(0);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
