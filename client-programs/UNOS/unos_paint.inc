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

static void paint_save_undo(void) {
    for (uint16_t off = 0; off < PAINT_BYTES; off += 64u) {
        uint16_t n = (PAINT_BYTES - off > 64u) ? 64u : (uint16_t)(PAINT_BYTES - off);
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(PAINT_SPI_ADDR + off), rx_buf, n);
        UosSpiWrite(DOC_SPI_BANK, (uint16_t)(PAINT_UNDO_ADR + off), rx_buf, n);
    }
}

static void paint_swap_undo(void) {
    for (uint16_t off = 0; off < PAINT_BYTES; off += 64u) {
        uint16_t n = (PAINT_BYTES - off > 64u) ? 64u : (uint16_t)(PAINT_BYTES - off);
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(PAINT_SPI_ADDR + off), rx_buf, n);
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(PAINT_UNDO_ADR + off), rx_buf + 64u, n);
        UosSpiWrite(DOC_SPI_BANK, (uint16_t)(PAINT_SPI_ADDR + off), rx_buf + 64u, n);
        UosSpiWrite(DOC_SPI_BANK, (uint16_t)(PAINT_UNDO_ADR + off), rx_buf, n);
    }
    paint_dirty_y0 = 0u;
    paint_dirty_y1 = PAINT_H;
}

static uint8_t paint_get_px(uint8_t x, uint8_t y) {
    if (x >= PAINT_W || y >= PAINT_H) return 0u;
    uint8_t b = 0u;
    UosSpiRead(DOC_SPI_BANK, (uint16_t)(PAINT_SPI_ADDR + (uint16_t)y * PAINT_STRIDE + (x >> 2)), &b, 1u);
    uint8_t sh = (uint8_t)(6u - ((x & 3u) << 1));
    return (uint8_t)((b >> sh) & 3u);
}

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

static void paint_draw_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t c) {
    int16_t dx = x1 > x0 ? (x1 - x0) : (x0 - x1);
    int16_t sx = x0 < x1 ? 1 : -1;
    int16_t dy = -(y1 > y0 ? (y1 - y0) : (y0 - y1));
    int16_t sy = y0 < y1 ? 1 : -1;
    int16_t err = dx + dy;
    for (;;) {
        if (x0 >= 0 && x0 < (int16_t)PAINT_W && y0 >= 0 && y0 < (int16_t)PAINT_H) {
            paint_put_px((uint8_t)x0, (uint8_t)y0, c);
        }
        if (x0 == x1 && y0 == y1) break;
        int16_t e2 = err << 1;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void paint_fill_rect(uint8_t x0, uint8_t y0, uint8_t w, uint8_t h, uint8_t c) {
    for (uint8_t dy = 0; dy < h; dy++) {
        for (uint8_t dx = 0; dx < w; dx++) paint_put_px((uint8_t)(x0 + dx), (uint8_t)(y0 + dy), c);
    }
}

static void paint_fill_circle(int16_t cx, int16_t cy, uint8_t r, uint8_t c) {
    int16_t r2 = (int16_t)r * (int16_t)r;
    for (int16_t dy = -(int16_t)r; dy <= (int16_t)r; dy++) {
        for (int16_t dx = -(int16_t)r; dx <= (int16_t)r; dx++) {
            if (dx * dx + dy * dy <= r2) {
                int16_t px = cx + dx, py = cy + dy;
                if (px >= 0 && py >= 0) paint_put_px((uint8_t)px, (uint8_t)py, c);
            }
        }
    }
}

/* Real Scanline Flood Fill on 96x56 2bpp canvas using rx_buf as stack (0 AVR SRAM) */
static void paint_flood_fill(uint8_t sx, uint8_t sy, uint8_t fill_c) {
    if (sx >= PAINT_W || sy >= PAINT_H) return;
    uint8_t target = paint_get_px(sx, sy);
    if (target == fill_c) return;
    paint_save_undo();

    /* Stack of (x, y) byte pairs inside rx_buf[0..511] (up to 256 spans) */
    uint16_t sp = 0u;
    rx_buf[0] = sx; rx_buf[1] = sy; sp = 1u;
    uint8_t row[PAINT_STRIDE];
    uint8_t adj[PAINT_STRIDE];

    while (sp > 0u) {
        sp--;
        uint8_t x = rx_buf[sp * 2u];
        uint8_t y = rx_buf[sp * 2u + 1u];
        uint16_t raddr = (uint16_t)(PAINT_SPI_ADDR + (uint16_t)y * PAINT_STRIDE);
        UosSpiRead(DOC_SPI_BANK, raddr, row, PAINT_STRIDE);

        uint8_t lx = x, rx = x;
        while (lx > 0u) {
            uint8_t px = (uint8_t)(lx - 1u);
            uint8_t v = (uint8_t)((row[px >> 2] >> (6u - ((px & 3u) << 1))) & 3u);
            if (v != target) break;
            lx = px;
        }
        while ((uint8_t)(rx + 1u) < PAINT_W) {
            uint8_t px = (uint8_t)(rx + 1u);
            uint8_t v = (uint8_t)((row[px >> 2] >> (6u - ((px & 3u) << 1))) & 3u);
            if (v != target) break;
            rx = px;
        }
        for (uint8_t i = lx; i <= rx; i++) {
            uint8_t sh = (uint8_t)(6u - ((i & 3u) << 1));
            row[i >> 2] = (uint8_t)((row[i >> 2] & (uint8_t)~(3u << sh)) | ((fill_c & 3u) << sh));
        }
        UosSpiWrite(DOC_SPI_BANK, raddr, row, PAINT_STRIDE);

        for (int8_t dir = -1; dir <= 1; dir += 2) {
            int16_t ny = (int16_t)y + dir;
            if (ny < 0 || ny >= (int16_t)PAINT_H) continue;
            UosSpiRead(DOC_SPI_BANK, (uint16_t)(PAINT_SPI_ADDR + (uint16_t)ny * PAINT_STRIDE), adj, PAINT_STRIDE);
            uint8_t in_span = 0u;
            for (uint8_t i = lx; i <= rx; i++) {
                uint8_t v = (uint8_t)((adj[i >> 2] >> (6u - ((i & 3u) << 1))) & 3u);
                if (v == target) {
                    if (!in_span && sp < 255u) {
                        rx_buf[sp * 2u] = i;
                        rx_buf[sp * 2u + 1u] = (uint8_t)ny;
                        sp++;
                        in_span = 1u;
                    }
                } else {
                    in_span = 0u;
                }
            }
        }
    }
    paint_dirty_y0 = 0u;
    paint_dirty_y1 = PAINT_H;
    paint_ops++;
}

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

/* Upload dirty rows [paint_dirty_y0 .. paint_dirty_y1) to ESP Arena SLOT_PAINT */
static void paint_sync_to_coproc(uint8_t slot_id, uint16_t spi_base, uint8_t y0, uint8_t y1) {
    if (y0 >= y1 || y1 > PAINT_H) return;
    /* 2 rows (192 B) per ARENA_LOAD packet fits inside 230 B tx_buf */
    uint8_t packed[PAINT_STRIDE];
    for (uint8_t y = y0; y < y1; y += 2u) {
        uint8_t rows = ((uint8_t)(y1 - y) >= 2u) ? 2u : 1u;
        uint16_t dst_off = (uint16_t)((uint16_t)y * PAINT_W);
        coproc_cmd_arena_load_t ah = { slot_id, COPROC_BUF_SPRITE_SHEET, dst_off, (uint16_t)(PAINT_W * PAINT_H) };
        memcpy(tx_buf, &ah, sizeof(ah));
        uint8_t *out = tx_buf + sizeof(ah);
        for (uint8_t r = 0; r < rows; r++) {
            UosSpiRead(DOC_SPI_BANK, (uint16_t)(spi_base + (uint16_t)(y + r) * PAINT_STRIDE), packed, PAINT_STRIDE);
            for (uint8_t bx = 0; bx < PAINT_STRIDE; bx++) {
                uint8_t b = packed[bx];
                *out++ = (uint8_t)((b >> 6) & 3u);
                *out++ = (uint8_t)((b >> 4) & 3u);
                *out++ = (uint8_t)((b >> 2) & 3u);
                *out++ = (uint8_t)(b & 3u);
            }
        }
        (void)coproc_send_and_ack(COPROC_CMD_ARENA_LOAD, tx_buf, (uint16_t)(sizeof(ah) + (uint16_t)rows * PAINT_W));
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
    paint_draw_line(12, 42, 84, 42, 0u);
    paint_draw_line(12, 43, 84, 43, 0u);
    paint_save_undo();
    paint_ops = 3u;
    paint_dirty_y0 = 0u;
    paint_dirty_y1 = PAINT_H;
}

static uint8_t paint_save_flash(void) {
    uint32_t magic = FLASH_MAGIC_PAINT;
    if (!coproc_flash_write_ram(FLASH_OFF_PAINT, (const uint8_t *)&magic, 4u)) return 0u;
    return coproc_flash_write_spi(FLASH_OFF_PAINT + 4ul, PAINT_SPI_ADDR, PAINT_BYTES);
}

static uint8_t paint_load_flash(void) {
    uint32_t magic = 0ul;
    if (!coproc_flash_read_ram(FLASH_OFF_PAINT, (uint8_t *)&magic, 4u)) return 0u;
    if (magic != FLASH_MAGIC_PAINT) return 0u;
    if (!coproc_flash_read_spi(FLASH_OFF_PAINT + 4ul, PAINT_SPI_ADDR, PAINT_BYTES)) return 0u;
    paint_save_undo();
    paint_dirty_y0 = 0u;
    paint_dirty_y1 = PAINT_H;
    return 1u;
}
