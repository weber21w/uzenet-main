/*
 * UNOS — Workstation Extras:
 *   1. System Monitor / Task Manager (live AVR stack, SPI RAM, ESP arena/flash, UMX1)
 *   2. Snake Mini-Game (movable window, mouse/joypad/keyboard, high score)
 *   3. Image Viewer (96x56 2bpp Floyd-Steinberg dithered images in SLOT_IMAGE,
 *      built-in procedural gallery + SD .BMP loader + UMX1 network image fetch)
 */

/* =========================================================================
 * 1. System Monitor / Task Manager (live telemetry)
 * ========================================================================= */
extern uint8_t __bss_end;

static uint16_t avr_free_ram(void) {
    uint8_t sp_local;
    uint16_t sp = (uint16_t)&sp_local;
    uint16_t heap_end = (uint16_t)&__bss_end;
    return (sp > heap_end) ? (uint16_t)(sp - heap_end) : 0u;
}

/* =========================================================================
 * 2. Snake Mini-Game (18 x 11 grid, 6x6 cells inside movable window)
 * ========================================================================= */
#define SNAKE_W      18u
#define SNAKE_H      11u
#define SNAKE_MAX    64u

static uint8_t snake_pos[SNAKE_MAX]; /* packed y * SNAKE_W + x */
#define SNAKE_PX(i) ((uint8_t)(snake_pos[i] % SNAKE_W))
#define SNAKE_PY(i) ((uint8_t)(snake_pos[i] / SNAKE_W))
static uint8_t snake_len = 4u;
static int8_t  snake_dx = 1, snake_dy = 0;
static uint8_t snake_fx = 12u, snake_fy = 5u;
static uint8_t snake_alive = 1u;
static uint8_t snake_score = 0u;
static uint8_t snake_best  = 0u;
static uint8_t snake_tick  = 0u;

static void snake_place_food(uint8_t seed) {
    uint8_t s = (uint8_t)(seed * 37u + 13u);
    for (uint8_t tries = 0u; tries < 40u; tries++) {
        uint8_t x = (uint8_t)(s % SNAKE_W);
        s = (uint8_t)(s * 53u + 17u);
        uint8_t y = (uint8_t)(s % SNAKE_H);
        uint8_t code = (uint8_t)(y * SNAKE_W + x);
        uint8_t hit = 0u;
        for (uint8_t i = 0u; i < snake_len; i++) {
            if (snake_pos[i] == code) { hit = 1u; break; }
        }
        if (!hit) { snake_fx = x; snake_fy = y; return; }
        s = (uint8_t)(s + 7u);
    }
}

static void snake_reset(uint8_t seed) {
    snake_len = 4u;
    snake_dx = 1; snake_dy = 0;
    for (uint8_t i = 0u; i < snake_len; i++) {
        snake_pos[i] = (uint8_t)(5u * SNAKE_W + (6u - i));
    }
    snake_alive = 1u;
    snake_score = 0u;
    snake_tick = 0u;
    snake_place_food(seed);
}

static uint8_t snake_step(uint8_t seed) {
    if (!snake_alive) return 0u;
    int8_t nx = (int8_t)SNAKE_PX(0) + snake_dx;
    int8_t ny = (int8_t)SNAKE_PY(0) + snake_dy;
    if (nx < 0 || nx >= (int8_t)SNAKE_W || ny < 0 || ny >= (int8_t)SNAKE_H) {
        snake_alive = 0u;
        return 1u;
    }
    uint8_t ncode = (uint8_t)((uint8_t)ny * SNAKE_W + (uint8_t)nx);
    for (uint8_t i = 0u; i < snake_len; i++) {
        if (snake_pos[i] == ncode) { snake_alive = 0u; return 1u; }
    }
    uint8_t ate = (uint8_t)((uint8_t)nx == snake_fx && (uint8_t)ny == snake_fy);
    uint8_t tail_end = (ate && snake_len < SNAKE_MAX) ? snake_len : (uint8_t)(snake_len - 1u);
    for (uint8_t i = tail_end; i > 0u; i--) snake_pos[i] = snake_pos[i - 1u];
    snake_pos[0] = ncode;
    if (ate) {
        if (snake_len < SNAKE_MAX) snake_len++;
        snake_score++;
        if (snake_score > snake_best) snake_best = snake_score;
        snake_place_food(seed);
    }
    return 1u;
}

/* =========================================================================
 * 3. Image Viewer (96x56 2bpp Floyd-Steinberg / Bayer Dithered Images)
 * ========================================================================= */
#define IMG_W       PAINT_W
#define IMG_H       PAINT_H
#define IMG_STRIDE  PAINT_STRIDE
#define IMG_BYTES   PAINT_BYTES

static uint8_t img_preset = 0u; /* 0=Planet, 1=Retro Grid, 2=Paint Copy, 3=Net/SD */
static uint8_t img_dirty = 1u;
static char    img_caption[22] = "Saturn (2bpp Dither)";

static const uint8_t bayer4_pgm[16] PROGMEM = {
     0,  8,  2, 10,
    12,  4, 14,  6,
     3, 11,  1,  9,
    15,  7, 13,  5
};

static uint8_t dither_2bpp(uint8_t lum, uint8_t x, uint8_t y) {
    /* Ordered 4x4 Bayer dithering maps 0..255 luminance -> crisp 2bpp 0..3 */
    uint8_t th = pgm_read_byte(&bayer4_pgm[((y & 3u) << 2) | (x & 3u)]);
    uint16_t v = (uint16_t)lum * 3u + (uint16_t)th * 16u;
    uint8_t q = (uint8_t)(v >> 8);
    return (q > 3u) ? 3u : q;
}

static void img_generate_preset(uint8_t idx) __attribute__((noinline));
static void img_generate_preset(uint8_t idx) {
    img_preset = idx;
    uint8_t row[IMG_STRIDE];
    if (idx == 2u) {
        strcpy_P(img_caption, PSTR("Paint Snapshot"));
        for (uint8_t y = 0; y < IMG_H; y++) {
            UosSpiRead(DOC_SPI_BANK, (uint16_t)(PAINT_SPI_ADDR + (uint16_t)y * IMG_STRIDE), row, IMG_STRIDE);
            UosSpiWrite(DOC_SPI_BANK, (uint16_t)(IMG_SPI_ADDR + (uint16_t)y * IMG_STRIDE), row, IMG_STRIDE);
        }
        img_dirty = 1u; return;
    }
    strcpy_P(img_caption, idx == 0u ? PSTR("Saturn (2bpp)") : PSTR("Synth Horizon"));
    for (uint8_t y = 0; y < IMG_H; y++) {
        memset(row, 0, sizeof(row));
        for (uint8_t x = 0; x < IMG_W; x++) {
            uint8_t c;
            int16_t dx = (int16_t)x - 48, dy = (int16_t)y - 26;
            if (idx == 0u) {
                int16_t r2 = dx * dx + dy * dy;
                int16_t rg = dx * dx + ((dy * 3 + dx) * (dy * 3 + dx) >> 2);
                if (r2 <= 256 && !(rg >= 580 && rg <= 1350 && dy > 0)) {
                    int16_t lum = 180 - dx * 5 - dy * 5;
                    c = dither_2bpp((uint8_t)(lum < 16 ? 16 : (lum > 248 ? 248 : lum)), x, y);
                } else if (rg >= 580 && rg <= 1350) {
                    c = (rg & 64) ? 1u : 2u;
                } else {
                    c = ((((uint8_t)(x * 37u + y * 91u)) & 63u) == 5u) ? 1u : 0u;
                }
            } else if (y < 30u) {
                c = (dx * dx + dy * dy <= 225 && ((y & 3u) != 3u || y < 18u))
                    ? (y < 16u ? 1u : 3u) : dither_2bpp((uint8_t)(y * 5u), x, y);
            } else {
                uint8_t gz = (uint8_t)(y - 29u);
                c = ((gz & 3u) == 0u || ((((dx * 4) >> (gz >> 3)) & 7) == 0)) ? 3u : 0u;
            }
            row[x >> 2] |= (uint8_t)((c & 3u) << (6u - ((x & 3u) << 1)));
        }
        UosSpiWrite(DOC_SPI_BANK, (uint16_t)(IMG_SPI_ADDR + (uint16_t)y * IMG_STRIDE), row, IMG_STRIDE);
    }
    img_dirty = 1u;
}

static void img_flush_to_esp(void) {
    if (!img_dirty) return;
    paint_sync_to_coproc(SLOT_IMAGE, IMG_SPI_ADDR, 0u, IMG_H);
    img_dirty = 0u;
}

/* Load an uncompressed 24-bit Windows .BMP from SD card, downscaled & dithered to 96x56 2bpp */
static uint8_t bmp_next_byte(mb_sdc_t *sd, uint16_t *sp, uint8_t *out) __attribute__((noinline));
static uint8_t bmp_next_byte(mb_sdc_t *sd, uint16_t *sp, uint8_t *out) {
    if (*sp >= 512u) {
        if (MBFS_Next_Sector(sd) != 0u || MBFS_Read_Sector(sd) != 0u) return 0u;
        *sp = 0u;
    }
    *out = rx_buf[(*sp)++];
    return 1u;
}

static uint8_t img_load_sd_bmp(uint32_t cluster, const char *name) __attribute__((noinline));
static uint8_t img_load_sd_bmp(uint32_t cluster, const char *name) {
    if (cluster == 0ul || !MBFS_HasLoader()) return 0u;
    DDRA |= _BV(PA4); PORTA |= _BV(PA4);
    mb_sdc_t sd;
    uint8_t ok = 0u;
    if (sd_mount_bl5(&sd) == 0u) {
        MBFS_Select_Cluster(&sd, cluster);
        if (MBFS_Read_Sector(&sd) == 0u && rx_buf[0] == 'B' && rx_buf[1] == 'M') {
            uint16_t sp = rd_u16_le(&rx_buf[10]);
            uint16_t bw = rd_u16_le(&rx_buf[18]), bh = rd_u16_le(&rx_buf[22]);
            if (bw >= 16u && bw <= 320u && bh >= 16u && bh <= 240u && rd_u16_le(&rx_buf[28]) == 24u && sp < 512u) {
                uint16_t pad = (uint16_t)(((bw * 3u + 3u) & ~3u) - bw * 3u);
                uint8_t dst_row[IMG_STRIDE];
                for (uint16_t sy = 0; sy < bh; sy++) {
                    uint8_t dy = (uint8_t)(IMG_H - 1u - (uint16_t)(sy * IMG_H) / bh);
                    memset(dst_row, 0, sizeof(dst_row));
                    for (uint16_t sx = 0; sx < bw; sx++) {
                        uint8_t b = 0, g = 0, r = 0;
                        if (!bmp_next_byte(&sd, &sp, &b) || !bmp_next_byte(&sd, &sp, &g) || !bmp_next_byte(&sd, &sp, &r)) goto bmp_done;
                        uint8_t dx = (uint8_t)((uint16_t)(sx * IMG_W) / bw);
                        if (dx < IMG_W) {
                            uint8_t c = dither_2bpp((uint8_t)(((uint16_t)r * 3u + (uint16_t)g * 4u + b) >> 3), dx, dy);
                            uint8_t sh = (uint8_t)(6u - ((dx & 3u) << 1));
                            dst_row[dx >> 2] = (uint8_t)((dst_row[dx >> 2] & (uint8_t)~(3u << sh)) | (c << sh));
                        }
                    }
                    for (uint16_t k = 0; k < pad; k++) { uint8_t d; if (!bmp_next_byte(&sd, &sp, &d)) goto bmp_done; }
                    MBSD_Release();
                    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(IMG_SPI_ADDR + (uint16_t)dy * IMG_STRIDE), dst_row, IMG_STRIDE);
                    DDRA |= _BV(PA4); PORTA |= _BV(PA4);
                }
                ok = 1u;
            }
        }
    }
bmp_done:
    MBSD_Release();
    if (ok) { strncpy(img_caption, name, sizeof(img_caption) - 1u); img_caption[sizeof(img_caption) - 1u] = 0; img_dirty = 1u; }
    return ok;
}
