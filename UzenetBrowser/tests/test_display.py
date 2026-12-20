#!/usr/bin/env python3
"""Execute the real display C against guarded host SPI/AVR hardware mocks.

Only hardware address representation changes: the mock AVR header maps the
post-stdint address-bearing uint16_t spelling to uintptr_t so ROM row pointers
and the fixed SRAM palette can be represented on a 64-bit host. Production
display.c, glyph drawing, validation, row switching and SPI guard are included
directly, without copying their implementation into this test.
"""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]

HEADERS = {
    "avr/io.h": r"""
#pragma once
#include <stdint.h>
#define uint16_t uintptr_t
extern uint8_t mock_palette[16];
#define M74_PAL_OFF ((uintptr_t)mock_palette)
""",
    "avr/pgmspace.h": r"""
#pragma once
#define PROGMEM
#define pgm_read_byte(address) (*(const uint8_t *)(address))
""",
    "uzebox.h": r"""
#pragma once
#include <stdint.h>
#define M74_CFG_ENABLE 1u
#define SYNC_HSYNC_PULSES 253u
#define FIRST_RENDER_LINE 20u
#define FRAME_LINES 224u
extern volatile uint8_t m74_config, m74_discol;
extern volatile uintptr_t m74_rows, m74_vaddr, m74_paddr;
void SetRenderingParameters(uint8_t first, uint8_t height);
""",
    "bootlib.h": r"""
#pragma once
typedef struct { uint8_t flags; uint8_t *bufp; uint8_t csize;
                 uintptr_t fatp; uint32_t datap, rootp, fclus, cclus;
                 uint8_t csec; } sdc_struct_t;
uint8_t SDC_Init(sdc_struct_t *card);
void SDC_Release(void);
""",
    "spiram.h": r"""
#pragma once
uint8_t SpiRamInit(void);
void SpiRamReadInto(uint8_t bank, uintptr_t address, void *dst, uintptr_t count);
void SpiRamWriteFrom(uint8_t bank, uintptr_t address, void *src, uintptr_t count);
""",
}

HARNESS = r"""
#define _DEFAULT_SOURCE
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "display.c"

uint8_t mock_palette[16];
volatile uint8_t m74_config, m74_discol, sync_phase, sync_pulse;
volatile uintptr_t m74_rows, m74_vaddr, m74_paddr;
static uint8_t spi_ram[128u * 1024u], snapshot[128u * 1024u];
static uint8_t ram_available = 1u;
static unsigned sd_initializations, sd_releases;
static atomic_uint spi_calls;
static atomic_uint read_bytes, write_bytes;
static atomic_bool thread_started, thread_done;

void SetRenderingParameters(uint8_t first, uint8_t height)
{
    assert(first == 20u && height == 224u);
}
uint8_t SDC_Init(sdc_struct_t *card)
{
    assert(card->bufp == NULL);
    ++sd_initializations;
    return 0;
}
void SDC_Release(void) { ++sd_releases; }
uint8_t SpiRamInit(void) { return ram_available; }

static void checked_transfer(uint8_t bank, uintptr_t address, uintptr_t count)
{
    assert(bank == 0 && count >= 1 && count <= 32);
    assert(address + count <= sizeof spi_ram);
    if (m74_config & M74_CFG_ENABLE) {
        /* Reject a SPI call during the four guarded pre-raster lines. */
        assert(!sync_phase || sync_pulse >= 237u || sync_pulse < 9u);
    }
    atomic_fetch_add(&spi_calls, 1u);
}
void SpiRamReadInto(uint8_t bank, uintptr_t address, void *dst, uintptr_t count)
{
    checked_transfer(bank, address, count);
    atomic_fetch_add(&read_bytes, count);
    memcpy(dst, spi_ram + address, count);
}
void SpiRamWriteFrom(uint8_t bank, uintptr_t address, void *src, uintptr_t count)
{
    checked_transfer(bank, address, count);
    atomic_fetch_add(&write_bytes, count);
    memcpy(spi_ram + address, src, count);
}

static void expected_glyph(uint8_t *image, unsigned row, unsigned col,
                           const uint8_t rows[8], bool inverse)
{
    /* Independently place known literal glyph pixels into an expected canvas.
     * This tests ASCII semantics as well as every six/eight-bit alignment. */
    for (unsigned y = 0; y != 8; ++y) {
        for (unsigned x = 0; x != 6; ++x) {
            unsigned pixel = col * 6u + x;
            unsigned address = (row * 8u + y) * 48u + pixel / 8u;
            uint8_t mask = 128u >> (pixel % 8u);
            bool ink = !!(rows[y] & (32u >> x));
            if (ink != inverse) image[address] |= mask;
            else image[address] &= (uint8_t)~mask;
        }
    }
}

static void assert_reserved_untouched(void)
{
    for (unsigned i = 0x2a00; i != 0x4000; ++i) assert(spi_ram[i] == 0xa5);
    for (unsigned i = 0x7f00; i != sizeof spi_ram; ++i) assert(spi_ram[i] == 0xa5);
}

static void *guarded_writer(void *unused)
{
    static const uint8_t value = 0x93;
    (void)unused;
    atomic_store(&thread_started, true);
    assert(BrowserDisplayImage(0, 0, 1, &value));
    atomic_store(&thread_done, true);
    return NULL;
}

int main(void)
{
    static const uint8_t glyph_a[8] = {0x1c,0x22,0x22,0x22,0x3e,0x22,0x22,0};
    static const uint8_t glyph_bang[8] = {8,0x1c,0x1c,8,8,0,8,0};
    static const uint8_t glyph_space[8] = {0};
    static const uint8_t glyph_question[8] = {0x1c,0x22,2,0x0c,8,0,8,0};
    const uint8_t a = 'A', bang = '!', space = ' ', control = 0;
    uint8_t image[72], palette[8], all[64];
    BrowserRow old_rows[28];
    uint8_t old_palette[16];
    unsigned calls;
    pthread_t thread;

    memset(spi_ram, 0xa5, sizeof spi_ram);
    BrowserDisplayInit();
    assert(BrowserDisplayReady() && m74_config == 0);
    assert(sd_initializations == 1 && sd_releases == 1);
    assert(m74_paddr == (uintptr_t)mock_palette);
    for (unsigned i = 0; i < 0x2a00; ++i) assert(spi_ram[i] == 0);
    for (unsigned i = 0x4000; i < 0x7f00; ++i) assert(spi_ram[i] == 0);
    assert_reserved_untouched();

    /* Full-width line covers all alignments; unaligned and last-column edits
     * must preserve pixels in both neighboring character cells. */
    memset(spi_ram, 0x96, 0x2a00);
    memcpy(snapshot, spi_ram, sizeof spi_ram);
    atomic_store(&read_bytes,0);atomic_store(&write_bytes,0);
    assert(BrowserDisplayText(3,1,0,1,&a));
    expected_glyph(snapshot,3,1,glyph_a,false);
    assert(memcmp(snapshot,spi_ram,sizeof spi_ram)==0);
    assert(atomic_load(&read_bytes)==16 && atomic_load(&write_bytes)==16);
    for (unsigned col = 0; col < 64; ++col) {
        assert(BrowserDisplayText(3, col, 0, 1, &a));
        expected_glyph(snapshot, 3, col, glyph_a, false);
    }
    assert(memcmp(snapshot, spi_ram, sizeof spi_ram) == 0);
    assert(BrowserDisplayText(3, 1, 1, 1, &bang));
    expected_glyph(snapshot, 3, 1, glyph_bang, true);
    assert(memcmp(snapshot, spi_ram, sizeof spi_ram) == 0);
    assert(BrowserDisplayText(27, 63, 0, 1, &bang));
    expected_glyph(snapshot, 27, 63, glyph_bang, false);
    assert(memcmp(snapshot, spi_ram, sizeof spi_ram) == 0);
    assert(BrowserDisplayText(27, 63, 1, 1, &space));
    expected_glyph(snapshot, 27, 63, glyph_space, true);
    assert(memcmp(snapshot, spi_ram, sizeof spi_ram) == 0);
    assert(BrowserDisplayText(0, 0, 0, 1, &control));
    expected_glyph(snapshot, 0, 0, glyph_question, false);
    assert(memcmp(snapshot, spi_ram, sizeof spi_ram) == 0);
    memset(all, 'A', sizeof all);
    atomic_store(&read_bytes,0);atomic_store(&write_bytes,0);
    assert(BrowserDisplayText(10, 0, 0, 64, all));
    assert(atomic_load(&read_bytes)==0 && atomic_load(&write_bytes)==384);
    for (unsigned col = 0; col < 64; ++col)
        expected_glyph(snapshot, 10, col, glyph_a, false);
    assert(memcmp(snapshot, spi_ram, sizeof spi_ram) == 0);

    for (unsigned row = 0; row < 28; ++row) {
        assert(BrowserDisplayRowMode(row, 5));
        assert(browser_rows[row].config == 5);
        assert(browser_rows[row].address == 0x4000u + row * 576u);
        assert(BrowserDisplayRowMode(row, 7));
        assert(browser_rows[row].config == 7);
        assert(browser_rows[row].address == row * 384u);
        assert(browser_rows[row].foreground == 255 && browser_rows[row].background == 0);
    }
    for (unsigned i = 0; i < 72; ++i) image[i] = (uint8_t)(i * 17u + 3u);
    assert(BrowserDisplayImage(223, 0, 72, image));
    assert(memcmp(spi_ram + 0x4000u + 223u * 72u, image, 72) == 0);
    assert(BrowserDisplayImage(0, 71, 1, image));
    assert(spi_ram[0x4000u + 71u] == image[0]);
    for (unsigned i = 0; i < 8; ++i) palette[i] = (uint8_t)(i * 31u);
    assert(BrowserDisplayPalette(palette));
    assert(memcmp(mock_palette, palette, 8) == 0);
    for (unsigned i = 8; i < 16; ++i) assert(mock_palette[i] == 0);

    /* Cursor save-under must survive overlapping packed color groups, crossing
     * raster rows, movement, and a server command replacing the background. */
    memcpy(snapshot, spi_ram, sizeof spi_ram);
    BrowserDisplayCursor(15,7,1);
    assert(memcmp(snapshot,spi_ram,sizeof spi_ram)!=0);
    BrowserDisplayCursor(381,221,1);
    BrowserDisplayCursor(0,0,0);
    assert(memcmp(snapshot,spi_ram,sizeof spi_ram)==0);
    assert(BrowserDisplayRowMode(1,5));
    BrowserDisplayCursor(14,8,1);
    assert(BrowserDisplayImage(8,0,72,image));
    memcpy(snapshot,spi_ram,sizeof spi_ram);
    BrowserDisplayCursor(0,0,0);
    assert(memcmp(snapshot,spi_ram,sizeof spi_ram)==0);

    /* Every invalid call rejects before touching either RAM or descriptors. */
    memcpy(snapshot, spi_ram, sizeof spi_ram);
    memcpy(old_rows, browser_rows, sizeof old_rows);
    memcpy(old_palette, mock_palette, sizeof old_palette);
    calls = atomic_load(&spi_calls);
    assert(!BrowserDisplayText(28,0,0,1,&a));
    assert(!BrowserDisplayText(0,64,0,1,&a));
    assert(!BrowserDisplayText(0,63,0,2,all));
    assert(!BrowserDisplayText(0,0,2,1,&a));
    assert(!BrowserDisplayText(0,0,0,0,&a));
    assert(!BrowserDisplayText(0,0,0,65,all));
    assert(!BrowserDisplayText(0,0,0,1,NULL));
    assert(!BrowserDisplayRowMode(28,7));
    assert(!BrowserDisplayRowMode(255,5));
    assert(!BrowserDisplayRowMode(0,6));
    assert(!BrowserDisplayImage(224,0,1,image));
    assert(!BrowserDisplayImage(0,72,1,image));
    assert(!BrowserDisplayImage(0,71,2,image));
    assert(!BrowserDisplayImage(0,0,73,image));
    assert(!BrowserDisplayImage(0,0,0,image));
    assert(!BrowserDisplayImage(0,0,1,NULL));
    assert(!BrowserDisplayPalette(NULL));
    assert(!BrowserDisplayEnable(2));
    assert(calls == atomic_load(&spi_calls));
    assert(memcmp(snapshot, spi_ram, sizeof spi_ram) == 0);
    assert(memcmp(old_rows, browser_rows, sizeof old_rows) == 0);
    assert(memcmp(old_palette, mock_palette, sizeof old_palette) == 0);

    assert(BrowserDisplayEnable(1));
    for (unsigned pulse = 237; pulse < 254; ++pulse) {
        sync_phase = 1; sync_pulse = pulse;
        assert(BrowserDisplayImage(0,0,1,image));
    }
    for (unsigned pulse = 0; pulse < 9; ++pulse) {
        sync_phase = 1; sync_pulse = pulse;
        assert(BrowserDisplayImage(0,0,1,image));
    }
    sync_phase = 0; sync_pulse = 18;
    assert(BrowserDisplayImage(0,0,1,image));

    /* An unsafe window must block without any SPI transaction; advancing into
     * a safe pre-raster window releases the actual production guard loop. */
    sync_phase = 1; sync_pulse = 236;
    calls = atomic_load(&spi_calls);
    assert(pthread_create(&thread, NULL, guarded_writer, NULL) == 0);
    while (!atomic_load(&thread_started)) { }
    usleep(10000);
    assert(!atomic_load(&thread_done) && calls == atomic_load(&spi_calls));
    sync_pulse = 237;
    assert(pthread_join(thread, NULL) == 0);
    assert(atomic_load(&thread_done) && spi_ram[0x4000] == 0x93);

    assert(BrowserDisplayRowMode(20, 5));
    BrowserDisplayClear();
    assert(m74_config & M74_CFG_ENABLE);
    for (unsigned i = 0; i < 0x2a00; ++i) assert(spi_ram[i] == 0);
    for (unsigned i = 0x4000; i < 0x7f00; ++i) assert(spi_ram[i] == 0);
    for (unsigned row = 0; row < 28; ++row) {
        assert(browser_rows[row].config == 7);
        assert(browser_rows[row].address == row * 384u);
    }
    assert_reserved_untouched();
    assert(BrowserDisplayEnable(0));
    BrowserDisplayClear();
    assert(!(m74_config & M74_CFG_ENABLE));

    ram_available = 0;
    calls = atomic_load(&spi_calls);
    BrowserDisplayInit();
    assert(!BrowserDisplayReady() && m74_config == 0);
    assert(!BrowserDisplayEnable(1));
    assert(!BrowserDisplayText(0,0,0,1,&a));
    assert(!BrowserDisplayImage(0,0,1,image));
    assert(!BrowserDisplayRowMode(0,7));
    assert(!BrowserDisplayPalette(palette));
    BrowserDisplayClear();
    assert(calls == atomic_load(&spi_calls));
    puts("display C: glyph semantics/alignment, inverse, boundaries, guards, and SPI sentinels passed");
    return 0;
}
"""


class DisplayTest(unittest.TestCase):
    def test_production_display(self):
        compiler = shutil.which("cc")
        self.assertIsNotNone(compiler, "A host C compiler is required")
        with tempfile.TemporaryDirectory(prefix="uzebrowser-display-") as tmp:
            tmp = Path(tmp)
            for name, source in HEADERS.items():
                path = tmp / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(source)
            harness = tmp / "display_test.c"
            harness.write_text(HARNESS)
            binary = tmp / "display_test"
            build = subprocess.run(
                [compiler, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                 "-pthread", "-I", str(tmp), "-I", str(ROOT / "firmware"),
                 str(harness), "-o", str(binary)],
                capture_output=True, text=True,
            )
            self.assertEqual(build.returncode, 0, build.stderr)
            result = subprocess.run([str(binary)], capture_output=True,
                                    text=True, timeout=10)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("passed", result.stdout)


if __name__ == "__main__":
    unittest.main()
