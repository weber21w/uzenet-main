/* SPDX-License-Identifier: GPL-3.0-or-later
 * Uzebox browser display, using the unmodified Mode 748 raster.
 */
#include "display.h"

#include <avr/io.h>
#include <avr/pgmspace.h>
#include <string.h>
#include <uzebox.h>
#include <bootlib.h>
#include <spiram.h>

#include "font6x8.inc"

#define MONO_BYTES (BROWSER_MONO_STRIDE * BROWSER_SCREEN_HEIGHT)
#define IMAGE_BYTES (BROWSER_IMAGE_STRIDE * BROWSER_SCREEN_HEIGHT)
#define SPI_CHUNK 32u
#define SPI_GUARD_LINES 4u

/* The kernel updates these in its interrupt handler. During the active raster
 * no foreground code runs. sync_pulse counts down from 253; the raster starts
 * after FIRST_RENDER_LINE and consumes FRAME_LINES of that counter. */
extern volatile uint8_t sync_phase;
extern volatile uint8_t sync_pulse;

typedef struct __attribute__((packed)) {
    uint8_t config;
    uint16_t address;
    uint8_t foreground;
    uint8_t background;
} BrowserRow;

/* Named globals also make the real raster inspectable by emulator diagnostics. */
BrowserRow browser_rows[BROWSER_TEXT_ROWS];
static uint8_t browser_row_selector[2] = {0u, 255u};
static bool browser_ready;
static uint8_t cursor_count;
static struct {uint16_t address;uint8_t count,bytes[3];} cursor_saved[5];

#define ROW_ADDRESS(n) ((uint16_t)&browser_rows[n])
static const uint16_t browser_row_addresses[32] PROGMEM = {
    ROW_ADDRESS(0), ROW_ADDRESS(1), ROW_ADDRESS(2), ROW_ADDRESS(3),
    ROW_ADDRESS(4), ROW_ADDRESS(5), ROW_ADDRESS(6), ROW_ADDRESS(7),
    ROW_ADDRESS(8), ROW_ADDRESS(9), ROW_ADDRESS(10), ROW_ADDRESS(11),
    ROW_ADDRESS(12), ROW_ADDRESS(13), ROW_ADDRESS(14), ROW_ADDRESS(15),
    ROW_ADDRESS(16), ROW_ADDRESS(17), ROW_ADDRESS(18), ROW_ADDRESS(19),
    ROW_ADDRESS(20), ROW_ADDRESS(21), ROW_ADDRESS(22), ROW_ADDRESS(23),
    ROW_ADDRESS(24), ROW_ADDRESS(25), ROW_ADDRESS(26), ROW_ADDRESS(27),
    ROW_ADDRESS(27), ROW_ADDRESS(27), ROW_ADDRESS(27), ROW_ADDRESS(27)
};
#undef ROW_ADDRESS

/* Never mask interrupts around SPI: delaying a sync interrupt distorts video.
 * A 32-byte bulk access takes under 1000 foreground clocks including address
 * setup and C call overhead. Before rendering, reserve four complete scanlines
 * (7280 clocks) for this access plus ordinary HSync interrupt overhead. During
 * VSync and after rendering, the next raster is at least 20 scanlines away.
 * Do not install callbacks that use SPI or block through this guard interval.
 * Each access deselects RAM before returning. If an active-frame interrupt
 * happens between the test and access, it returns into the following blank.
 */
static void wait_spi_window(void)
{
    if (!(m74_config & M74_CFG_ENABLE)) return;
    for (;;) {
        uint8_t phase = sync_phase;
        uint8_t pulse = sync_pulse;
        if (!phase ||
            pulse >= (SYNC_HSYNC_PULSES - FIRST_RENDER_LINE + SPI_GUARD_LINES) ||
            pulse < (SYNC_HSYNC_PULSES - FIRST_RENDER_LINE - FRAME_LINES))
            return;
    }
}

static void ram_read(uint16_t address, uint8_t *bytes, uint8_t count)
{
    while (count) {
        uint8_t n = count > SPI_CHUNK ? SPI_CHUNK : count;
        wait_spi_window();
        SpiRamReadInto(0u, address, bytes, n);
        address += n;
        bytes += n;
        count -= n;
    }
}

static void ram_write(uint16_t address, const uint8_t *bytes, uint8_t count)
{
    while (count) {
        uint8_t n = count > SPI_CHUNK ? SPI_CHUNK : count;
        wait_spi_window();
        SpiRamWriteFrom(0u, address, (void *)bytes, n);
        address += n;
        bytes += n;
        count -= n;
    }
}

static void cursor_hide(void){
    while(cursor_count){
        --cursor_count;
        ram_write(cursor_saved[cursor_count].address,cursor_saved[cursor_count].bytes,
                  cursor_saved[cursor_count].count);
    }
}
void BrowserDisplayCursor(unsigned int x,uint8_t y,uint8_t visible){
    static const uint8_t offsets[5][2] PROGMEM={{1,0},{0,1},{1,1},{2,1},{1,2}};
    static const uint8_t masks[8][3] PROGMEM={{0x70,0,0},{7,0,0},{0,0x70,0},{0,7,0},
        {0,0,0x70},{0,0,7},{0x88,0x80,0},{0,8,0x88}};
    cursor_hide();
    if(!visible || !browser_ready || x>381 || y>221)return;
    for(uint8_t i=0;i<5;i++){
        uint16_t px=x+pgm_read_byte(&offsets[i][0]);
        uint8_t py=y+pgm_read_byte(&offsets[i][1]),bytes[3],count;
        uint16_t address;
        if(browser_rows[py/8].config==BROWSER_ROW_IMAGE){
            px>>=1;address=BROWSER_IMAGE_BASE+(uint16_t)py*72u+(px/8u)*3u;count=3;
        }else{address=BROWSER_MONO_BASE+(uint16_t)py*48u+px/8u;count=1;}
        ram_read(address,bytes,count);
        cursor_saved[i].address=address;cursor_saved[i].count=count;
        memcpy(cursor_saved[i].bytes,bytes,count);++cursor_count;
        if(count==1)bytes[0]^=0x80u>>(px&7u);
        else for(uint8_t j=0;j<3;j++)bytes[j]^=pgm_read_byte(&masks[px&7u][j]);
        ram_write(address,bytes,count);
    }
}

static void clear_range(uint16_t address, uint16_t length)
{
    uint8_t zeros[SPI_CHUNK] = {0};
    while (length) {
        uint8_t n = length > SPI_CHUNK ? SPI_CHUNK : (uint8_t)length;
        ram_write(address, zeros, n);
        address += n;
        length -= n;
    }
}

static void set_row(uint8_t row, uint8_t mode)
{
    browser_rows[row].address = mode == BROWSER_ROW_TEXT
        ? BROWSER_MONO_BASE + (uint16_t)row * 8u * BROWSER_MONO_STRIDE
        : BROWSER_IMAGE_BASE + (uint16_t)row * 8u * BROWSER_IMAGE_STRIDE;
    browser_rows[row].foreground = 0xffu;
    browser_rows[row].background = 0u;
    browser_rows[row].config = mode;
}

void BrowserDisplayInit(void)
{
    sdc_struct_t card;
    static const uint8_t default_palette[8] = {
        0x00u, 0xffu, 0x07u, 0x38u, 0xc0u, 0x3fu, 0xc7u, 0xf8u
    };
    uint8_t i;
    browser_ready = false;
    cursor_count=0;
    m74_config = 0u;
    m74_discol = 0u;

    /* SDC_Init only initializes the card: it does not read a sector or require
     * a 512-byte buffer. bootlib checks the resident loader signature/version
     * before using its functions, and provides its own compatibility fallback.
     * The SD card must enter SPI mode so it releases MISO before RAM access.
     * Always release it, including the no-card/error path. */
    memset(&card, 0, sizeof card);
    (void)SDC_Init(&card);
    SDC_Release();
    if (!SpiRamInit()) return; /* SpiRamInit validates at least 128 KiB. */

    SetRenderingParameters(FIRST_RENDER_LINE, BROWSER_SCREEN_HEIGHT);
    m74_rows = (uint16_t)browser_row_selector;
    m74_vaddr = (uint16_t)browser_row_addresses;
    m74_paddr = M74_PAL_OFF;
    for (i = 0; i < 16u; ++i) ((uint8_t *)M74_PAL_OFF)[i] = 0u;
    browser_ready = true;
    BrowserDisplayPalette(default_palette);
    BrowserDisplayClear();
}

bool BrowserDisplayReady(void)
{
    return browser_ready;
}

bool BrowserDisplayEnable(uint8_t enabled)
{
    if (!browser_ready || enabled > 1u) return false;
    if (enabled) m74_config |= M74_CFG_ENABLE;
    else m74_config &= (uint8_t)~M74_CFG_ENABLE;
    return true;
}

void BrowserDisplayClear(void)
{
    uint8_t saved, row;
    if (!browser_ready) return;
    cursor_hide();
    saved = m74_config;
    /* The disabled raster still generates normal sync/UART but never touches
     * SPI. Clear as one coherent page, then restore the previous enable state. */
    m74_config &= (uint8_t)~M74_CFG_ENABLE;
    clear_range(BROWSER_MONO_BASE, MONO_BYTES);
    clear_range(BROWSER_IMAGE_BASE, IMAGE_BYTES);
    for (row = 0; row < BROWSER_TEXT_ROWS; ++row) set_row(row, BROWSER_ROW_TEXT);
    m74_config = saved;
}

bool BrowserDisplayRowMode(uint8_t row, uint8_t mode)
{
    if (!browser_ready || row >= BROWSER_TEXT_ROWS ||
        (mode != BROWSER_ROW_TEXT && mode != BROWSER_ROW_IMAGE)) return false;
    cursor_hide();
    wait_spi_window();
    set_row(row, mode);
    return true;
}

bool BrowserDisplayText(uint8_t row, uint8_t col, uint8_t flags,
                        uint8_t count, const uint8_t *chars)
{
    uint8_t line[BROWSER_MONO_STRIDE];
    uint8_t y, c, offset, span;
    if (!browser_ready || row >= BROWSER_TEXT_ROWS ||
        col >= BROWSER_TEXT_COLUMNS || !count ||
        count > BROWSER_TEXT_COLUMNS - col ||
        (flags & (uint8_t)~BROWSER_TEXT_INVERSE) || !chars) return false;
    cursor_hide();
    offset=((uint16_t)col*6u)>>3;
    span=(((uint16_t)(col+count)*6u+7u)>>3)-offset;
    for (y = 0; y < 8u; ++y) {
        uint16_t address = BROWSER_MONO_BASE +
            ((uint16_t)row * 8u + y) * BROWSER_MONO_STRIDE+offset;
        if (((uint16_t)col*6u & 7u) || ((uint16_t)(col+count)*6u & 7u))
            ram_read(address, line, span);
        else memset(line, 0, span);
        for (c = 0; c < count; ++c) {
            uint8_t ch = chars[c];
            uint8_t glyph;
            uint16_t pixel = ((uint16_t)col + c) * 6u-(uint16_t)offset*8u;
            if (ch < 32u || ch > 126u) ch = '?';
            glyph = pgm_read_byte(&browser_font[ch - 32u][y]);
            if (flags & BROWSER_TEXT_INVERSE) glyph ^= 0x3fu;
            uint8_t index=pixel>>3,shift=pixel&7u;
            uint16_t mask=(uint16_t)0x3fu<<(10u-shift);
            uint16_t bits=(uint16_t)glyph<<(10u-shift);
            line[index]=(line[index] & (uint8_t)~(mask>>8)) | (uint8_t)(bits>>8);
            if(shift>2u)line[index+1]=(line[index+1] & (uint8_t)~mask) | (uint8_t)bits;
        }
        ram_write(address, line, span);
    }
    return true;
}

bool BrowserDisplayImage(uint8_t y, uint8_t byteOffset,
                         uint8_t count, const uint8_t *bytes)
{
    if (!browser_ready || y >= BROWSER_SCREEN_HEIGHT ||
        byteOffset >= BROWSER_IMAGE_STRIDE || !count ||
        count > BROWSER_IMAGE_STRIDE - byteOffset || !bytes) return false;
    cursor_hide();
    ram_write(BROWSER_IMAGE_BASE + (uint16_t)y * BROWSER_IMAGE_STRIDE + byteOffset,
              bytes, count);
    return true;
}

bool BrowserDisplayPalette(const uint8_t colors[8])
{
    uint8_t i;
    if (!browser_ready || !colors) return false;
    cursor_hide();
    wait_spi_window();
    for (i = 0; i < 8u; ++i) ((uint8_t *)M74_PAL_OFF)[i] = colors[i];
    return true;
}
