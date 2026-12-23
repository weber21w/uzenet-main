/*
 * UNOS — Real Pixel-Accurate 96x56 2bpp Paint Engine
 *
 * Canvas lives in SPI RAM Bank 1 (PAINT_SPI_ADDR, 1344 B packed 2bpp),
 * with 1-level Undo snapshot at PAINT_UNDO_ADR (1344 B) and live synced
 * 8bpp sprite in ESP8266 Arena SLOT_PAINT (5376 B) rendered in 1 SPRITE op!
 *
 * Supports: Continuous Freehand Pen, Box, Filled Circle, Real Scanline
 * Flood Fill, Undo, Clear, and Persistent Save/Load to ESP 4 MiB Flash.
 */

#define PAINT_W         96u
#define PAINT_H         56u
#define PAINT_STRIDE    24u  /* 96 px / 4 px/byte = 24 B/row */
#define PAINT_BYTES   1344u  /* 24 * 56 */

#define PAINT_TOOL_PEN   0u
#define PAINT_TOOL_BOX   1u
#define PAINT_TOOL_CIRC  2u
#define PAINT_TOOL_FILL  3u

static uint8_t paint_tool  = PAINT_TOOL_PEN;
static uint8_t paint_color = 3u;
static uint8_t paint_ops   = 0u;
static uint8_t paint_last_x = 0u, paint_last_y = 0u;
static uint8_t paint_dirty_y0 = 0u, paint_dirty_y1 = PAINT_H;

static void paint_undo_io(uint8_t swap) __attribute__((noinline));
static void paint_undo_io(uint8_t swap) {
    for (uint16_t off = 0; off < PAINT_BYTES; off += 64u) {
        uint16_t n = (PAINT_BYTES - off > 64u) ? 64u : (uint16_t)(PAINT_BYTES - off);
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(PAINT_SPI_ADDR + off), rx_buf, n);
        if (swap) {
            UosSpiRead(DOC_SPI_BANK, (uint16_t)(PAINT_UNDO_ADR + off), rx_buf + 64u, n);
            UosSpiWrite(DOC_SPI_BANK, (uint16_t)(PAINT_SPI_ADDR + off), rx_buf + 64u, n);
        }
        UosSpiWrite(DOC_SPI_BANK, (uint16_t)(PAINT_UNDO_ADR + off), rx_buf, n);
    }
    if (swap) { paint_dirty_y0 = 0u; paint_dirty_y1 = PAINT_H; }
}
#define paint_save_undo() paint_undo_io(0u)
#define paint_swap_undo() paint_undo_io(1u)

static uint8_t paint_get_px(uint8_t x, uint8_t y) {
    if (x >= PAINT_W || y >= PAINT_H) return 0u;
    uint8_t b = 0u;
    UosSpiRead(DOC_SPI_BANK, (uint16_t)(PAINT_SPI_ADDR + (uint16_t)y * PAINT_STRIDE + (x >> 2)), &b, 1u);
    uint8_t sh = (uint8_t)(6u - ((x & 3u) << 1));
    return (uint8_t)((b >> sh) & 3u);
}

static void paint_put_px(uint8_t x, uint8_t y, uint8_t c) __attribute__((noinline));
static void paint_put_px(uint8_t x, uint8_t y, uint8_t c) {
    if (x >= PAINT_W || y >= PAINT_H) return;
    uint16_t addr = (uint16_t)(PAINT_SPI_ADDR + (uint16_t)y * PAINT_STRIDE + (x >> 2));
    uint8_t b = 0u;
    UosSpiRead(DOC_SPI_BANK, addr, &b, 1u);
    uint8_t sh = (uint8_t)(6u - ((x & 3u) << 1));
    b = (uint8_t)((b & (uint8_t)~(3u << sh)) | ((c & 3u) << sh));
    UosSpiWrite(DOC_SPI_BANK, addr, &b, 1u);
    if (y < paint_dirty_y0) paint_dirty_y0 = y;
    if ((uint8_t)(y + 1u) > paint_dirty_y1) paint_dirty_y1 = (uint8_t)(y + 1u);
}

static void paint_draw_line(int8_t x0, int8_t y0, int8_t x1, int8_t y1, uint8_t c) __attribute__((noinline));
static void paint_draw_line(int8_t x0, int8_t y0, int8_t x1, int8_t y1, uint8_t c) {
    int8_t dx = x1 > x0 ? (int8_t)(x1 - x0) : (int8_t)(x0 - x1);
    int8_t sx = x0 < x1 ? 1 : -1;
    int8_t dy = (int8_t)-(y1 > y0 ? (y1 - y0) : (y0 - y1));
    int8_t sy = y0 < y1 ? 1 : -1;
    int16_t err = (int16_t)dx + dy;
    for (;;) {
        if (x0 >= 0 && y0 >= 0) paint_put_px((uint8_t)x0, (uint8_t)y0, c);
        if (x0 == x1 && y0 == y1) break;
        int16_t e2 = err << 1;
        if (e2 >= dy) { err += dy; x0 = (int8_t)(x0 + sx); }
        if (e2 <= dx) { err += dx; y0 = (int8_t)(y0 + sy); }
    }
}

static void paint_fill_rect(uint8_t x0, uint8_t y0, uint8_t w, uint8_t h, uint8_t c) __attribute__((noinline));
static void paint_fill_rect(uint8_t x0, uint8_t y0, uint8_t w, uint8_t h, uint8_t c) {
    for (uint8_t dy = 0; dy < h; dy++) {
        for (uint8_t dx = 0; dx < w; dx++) paint_put_px((uint8_t)(x0 + dx), (uint8_t)(y0 + dy), c);
    }
}

static void paint_fill_circle(uint8_t cx, uint8_t cy, uint8_t r, uint8_t c) __attribute__((noinline));
static void paint_fill_circle(uint8_t cx, uint8_t cy, uint8_t r, uint8_t c) {
    uint16_t r2 = (uint16_t)r * r;
    for (int8_t dy = (int8_t)-r; dy <= (int8_t)r; dy++) {
        uint8_t ady = (dy < 0) ? (uint8_t)-dy : (uint8_t)dy;
        int8_t py = (int8_t)((int8_t)cy + dy);
        if (py < 0) continue;
        for (int8_t dx = (int8_t)-r; dx <= (int8_t)r; dx++) {
            uint8_t adx = (dx < 0) ? (uint8_t)-dx : (uint8_t)dx;
            int8_t px = (int8_t)((int8_t)cx + dx);
            if (px >= 0 && (uint16_t)((uint16_t)adx * adx + (uint16_t)ady * ady) <= r2)
                paint_put_px((uint8_t)px, (uint8_t)py, c);
        }
    }
}

static uint8_t row_get_2bpp(const uint8_t *row, uint8_t x) __attribute__((noinline));
static uint8_t row_get_2bpp(const uint8_t *row, uint8_t x) {
    return (uint8_t)((row[x >> 2] >> (6u - ((x & 3u) << 1))) & 3u);
}

/* Real Scanline Flood Fill on 96x56 2bpp canvas using rx_buf as stack (0 AVR SRAM) */
static void paint_flood_fill(uint8_t sx, uint8_t sy, uint8_t fill_c) __attribute__((noinline));
static void paint_flood_fill(uint8_t sx, uint8_t sy, uint8_t fill_c) {
    if (sx >= PAINT_W || sy >= PAINT_H) return;
    uint8_t target = paint_get_px(sx, sy);
    if (target == fill_c) return;
    paint_save_undo();

    uint8_t sp = 1u;
    rx_buf[0] = sx; rx_buf[1] = sy;
    uint8_t row[PAINT_STRIDE], adj[PAINT_STRIDE];

    while (sp > 0u) {
        sp--;
        uint16_t off = (uint16_t)sp << 1;
        uint8_t x = rx_buf[off], y = rx_buf[off + 1u];
        uint16_t raddr = (uint16_t)(PAINT_SPI_ADDR + (uint16_t)y * PAINT_STRIDE);
        UosSpiRead(DOC_SPI_BANK, raddr, row, PAINT_STRIDE);

        uint8_t lx = x, rx = x;
        while (lx > 0u && row_get_2bpp(row, (uint8_t)(lx - 1u)) == target) lx--;
        while ((uint8_t)(rx + 1u) < PAINT_W && row_get_2bpp(row, (uint8_t)(rx + 1u)) == target) rx++;
        for (uint8_t i = lx; i <= rx; i++) {
            uint8_t sh = (uint8_t)(6u - ((i & 3u) << 1));
            row[i >> 2] = (uint8_t)((row[i >> 2] & (uint8_t)~(3u << sh)) | ((fill_c & 3u) << sh));
        }
        UosSpiWrite(DOC_SPI_BANK, raddr, row, PAINT_STRIDE);

        for (int8_t dir = -1; dir <= 1; dir += 2) {
            int8_t ny = (int8_t)y + dir;
            if (ny < 0 || ny >= (int8_t)PAINT_H) continue;
            UosSpiRead(DOC_SPI_BANK, (uint16_t)(PAINT_SPI_ADDR + (uint16_t)(uint8_t)ny * PAINT_STRIDE), adj, PAINT_STRIDE);
            uint8_t in_span = 0u;
            for (uint8_t i = lx; i <= rx; i++) {
                if (row_get_2bpp(adj, i) == target) {
                    if (!in_span && sp < 250u) {
                        uint16_t po = (uint16_t)sp << 1;
                        rx_buf[po] = i; rx_buf[po + 1u] = (uint8_t)ny;
                        sp++; in_span = 1u;
                    }
                } else in_span = 0u;
            }
        }
    }
    paint_dirty_y0 = 0u; paint_dirty_y1 = PAINT_H; paint_ops++;
}

static void paint_clear_canvas(uint8_t fill_c) __attribute__((noinline));
static void paint_clear_canvas(uint8_t fill_c) {
    uint8_t pat = (uint8_t)((fill_c & 3u) * 0x55u);
    uint8_t row[PAINT_STRIDE];
    memset(row, pat, sizeof(row));
    for (uint8_t y = 0; y < PAINT_H; y++) {
        UosSpiWrite(DOC_SPI_BANK, (uint16_t)(PAINT_SPI_ADDR + (uint16_t)y * PAINT_STRIDE), row, PAINT_STRIDE);
    }
    paint_dirty_y0 = 0u;
    paint_dirty_y1 = PAINT_H;
}

/* Upload dirty rows [y0 .. y1) to ESP Arena in 48B chunks (fits 64B ESP wake + VBLANK!) */
static void paint_sync_to_coproc(uint8_t slot_id, uint16_t spi_base, uint8_t y0, uint8_t y1) {
    if (y0 >= y1 || y1 > PAINT_H) return;
    uint8_t packed[12], buf[48];
    for (uint8_t y = y0; y < y1; y++) {
        for (uint8_t h = 0u; h < 2u; h++) {
            UosSpiRead(DOC_SPI_BANK, (uint16_t)(spi_base + (uint16_t)y * PAINT_STRIDE + (uint16_t)h * 12u), packed, 12u);
            uint8_t *out = buf;
            for (uint8_t bx = 0u; bx < 12u; bx++) {
                uint8_t b = packed[bx];
                *out++ = (uint8_t)((b >> 6) & 3u);
                *out++ = (uint8_t)((b >> 4) & 3u);
                *out++ = (uint8_t)((b >> 2) & 3u);
                *out++ = (uint8_t)(b & 3u);
            }
            (void)coproc_upload_slot_ram(slot_id, COPROC_BUF_SPRITE_SHEET,
                    (uint16_t)((uint16_t)y * PAINT_W + (uint16_t)h * 48u), buf, 48u, (uint16_t)(PAINT_W * PAINT_H));
        }
    }
}

static void paint_flush_dirty_to_esp(void) {
    if (paint_dirty_y0 < paint_dirty_y1) {
        paint_sync_to_coproc(SLOT_PAINT, PAINT_SPI_ADDR, paint_dirty_y0, paint_dirty_y1);
        paint_dirty_y0 = PAINT_H;
        paint_dirty_y1 = 0u;
    }
}

static void paint_seed_default(void) {
    paint_clear_canvas(1u);
    paint_fill_rect(10, 8, 28, 24, 2u);
    paint_fill_circle(60, 22, 14, 3u);
    paint_save_undo();
    paint_ops = 2u;
    paint_dirty_y0 = 0u;
    paint_dirty_y1 = PAINT_H;
}

static uint8_t spi_store_io(uint8_t is_wr, uint8_t slot_kb, uint16_t spi_addr, uint16_t len) __attribute__((noinline));
static uint8_t spi_store_io(uint8_t is_wr, uint8_t slot_kb, uint16_t spi_addr, uint16_t len) {
    uint32_t foff = (uint32_t)slot_kb << 12;
    uint32_t want = (slot_kb == 1u) ? FLASH_MAGIC_DOCS : FLASH_MAGIC_PAINT;
    uint32_t m = is_wr ? want : 0ul;
    if (!coproc_flash_io(is_wr, foff, &m, 0u, 4u) || (!is_wr && m != want)) return 0u;
    return coproc_flash_io(is_wr, foff + 4ul, NULL, spi_addr, len);
}
#define canvas_flash_io(is_wr, foff, spi) spi_store_io((is_wr), (uint8_t)((foff) >> 12), (spi), PAINT_BYTES)
#define paint_save_flash() canvas_flash_io(1u, FLASH_OFF_PAINT, PAINT_SPI_ADDR)
static uint8_t paint_load_flash(void) {
    if (!canvas_flash_io(0u, FLASH_OFF_PAINT, PAINT_SPI_ADDR)) return 0u;
    paint_save_undo();
    paint_dirty_y0 = 0u; paint_dirty_y1 = PAINT_H;
    return 1u;
}
