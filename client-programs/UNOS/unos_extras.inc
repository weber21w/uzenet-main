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
#define SNAKE_MAX    32u

static uint8_t snake_x[SNAKE_MAX], snake_y[SNAKE_MAX];
#define SNAKE_PX(i) snake_x[i]
#define SNAKE_PY(i) snake_y[i]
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
        uint8_t x = (uint8_t)(s & 15u);
        s = (uint8_t)(s * 53u + 17u);
        uint8_t y = (uint8_t)(s & 7u);
        uint8_t hit = 0u;
        for (uint8_t i = 0u; i < snake_len; i++)
            if (snake_x[i] == x && snake_y[i] == y) { hit = 1u; break; }
        if (!hit) { snake_fx = x; snake_fy = y; return; }
        s = (uint8_t)(s + 7u);
    }
}

static void snake_reset(uint8_t seed) {
    snake_len = 4u;
    snake_dx = 1; snake_dy = 0;
    for (uint8_t i = 0u; i < snake_len; i++) { snake_x[i] = (uint8_t)(6u - i); snake_y[i] = 5u; }
    snake_alive = 1u;
    snake_score = 0u;
    snake_tick = 0u;
    snake_place_food(seed);
}

static uint8_t snake_step(uint8_t seed) {
    if (!snake_alive) return 0u;
    int8_t nx = (int8_t)snake_x[0] + snake_dx;
    int8_t ny = (int8_t)snake_y[0] + snake_dy;
    if (nx < 0 || nx >= (int8_t)SNAKE_W || ny < 0 || ny >= (int8_t)SNAKE_H) {
        snake_alive = 0u;
        return 1u;
    }
    for (uint8_t i = 0u; i < snake_len; i++)
        if (snake_x[i] == (uint8_t)nx && snake_y[i] == (uint8_t)ny) { snake_alive = 0u; return 1u; }
    uint8_t ate = (uint8_t)((uint8_t)nx == snake_fx && (uint8_t)ny == snake_fy);
    uint8_t tail_end = (ate && snake_len < SNAKE_MAX) ? snake_len : (uint8_t)(snake_len - 1u);
    for (uint8_t i = tail_end; i > 0u; i--) { snake_x[i] = snake_x[i - 1u]; snake_y[i] = snake_y[i - 1u]; }
    snake_x[0] = (uint8_t)nx; snake_y[0] = (uint8_t)ny;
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

static uint8_t img_dirty = 1u;
static char    img_caption[22] = "Saturn";

static void img_generate_preset(uint8_t idx) __attribute__((noinline));
static void img_generate_preset(uint8_t idx) {
    uint8_t row[IMG_STRIDE];
    strcpy_P(img_caption, idx == 2u ? PSTR("Paint") : (idx == 0u ? PSTR("Saturn") : PSTR("Horizon")));
    for (uint8_t y = 0; y < IMG_H; y++) {
        uint16_t roff = (uint16_t)y * IMG_STRIDE;
        if (idx == 2u) {
            UosSpiRead(DOC_SPI_BANK, (uint16_t)(PAINT_SPI_ADDR + roff), row, IMG_STRIDE);
        } else {
            int8_t dy = (int8_t)(y - 26); if (dy < 0) dy = (int8_t)-dy;
            for (uint8_t x = 0u; x < IMG_W; x++) {
                int8_t dx = (int8_t)(x - 48); if (dx < 0) dx = (int8_t)-dx;
                uint8_t c = idx
                    ? ((y < 28u) ? (uint8_t)(y >> 3) : (uint8_t)((!(y & 3u) || !((x + y) & 7u)) ? 3u : 0u))
                    : (((uint8_t)(dx + dy) <= 20u) ? (uint8_t)(2u + ((x + y) & 1u)) : (uint8_t)(((x ^ y) & 31u) == 5u));
                uint8_t bx = (uint8_t)(x >> 2);
                row[bx] = (uint8_t)((row[bx] << 2) | (c & 3u));
            }
        }
        UosSpiWrite(DOC_SPI_BANK, (uint16_t)(IMG_SPI_ADDR + roff), row, IMG_STRIDE);
    }
    img_dirty = 1u;
}

static void img_flush_to_esp(void) {
    if (!img_dirty) return;
    paint_sync_to_coproc(SLOT_IMAGE, IMG_SPI_ADDR, 0u, IMG_H);
    img_dirty = 0u;
}
