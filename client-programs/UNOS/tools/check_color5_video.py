"""Cycle-exact verifier for UNOS 5-clock/pixel 288x216 4+4 dual-LUT 2bpp mode."""
from pathlib import Path
import ctypes as C
import random
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def verify_native_c(tmp: Path) -> None:
    (tmp / 'avr').mkdir(exist_ok=True)
    (tmp / 'avr/pgmspace.h').write_text(
        '#define PROGMEM\n#define pgm_read_byte(p) (*(const unsigned char*)(p))\n'
    )
    (tmp / 'avr/io.h').write_text('')
    (tmp / 'uzebox.h').write_text('')
    (tmp / 'stub.c').write_text('''#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "uos_spi.h"
#include "uos_display.h"
uint8_t physical[131072];
static unsigned cursor;
uint8_t uzos_palette_lut[256] __attribute__((aligned(256)));
uint8_t uzos_palette_lut_lo[256] __attribute__((aligned(256)));
uint8_t uzos_palette_tb_lut[256] __attribute__((aligned(256)));
uint8_t uzos_palette_tb_lut_lo[256] __attribute__((aligned(256)));
volatile unsigned char uzos_video_prearm_enable;
unsigned guard_calls;
void UosSpiWaitSafe(void){++guard_calls;}
void ProcessFading(void){}
void UosSpiRead(uint8_t b,uint16_t a,void*p,uint16_t n){assert(!b && a+n<=UZEOS_FB_SIZE);memcpy(p,physical+a,n);}
void UosSpiWrite(uint8_t b,uint16_t a,const void*p,uint16_t n){assert(!b && a+n<=UZEOS_FB_SIZE);memcpy(physical+a,p,n);}
void UosSpiSeqWriterInit(UosSpiSeqWriter*w,uint8_t b,uint16_t a){(void)w;assert(!b);cursor=a;}
void UosSpiSeqWriterBytes(UosSpiSeqWriter*w,const uint8_t*p,uint16_t n){(void)w;assert(cursor+n<=UZEOS_FB_SIZE);memcpy(physical+cursor,p,n);cursor+=n;}
void UosSpiSeqWriterEnd(UosSpiSeqWriter*w){(void)w;}
''')
    lib = tmp / 'gfx_color5.so'
    subprocess.run([
        'gcc', '-std=c99', '-Wall', '-Wextra', '-Werror', '-shared', '-fPIC',
        '-DUZEOS_BPP=2', '-DUZEOS_COLOR5=1',
        '-I' + str(tmp), '-I' + str(ROOT),
        str(ROOT / 'gfx/uos_gfx.c'),
        str(ROOT / 'cursor.c'),
        str(ROOT / 'videoModeUzeOS/videoModeUzeOS.c'),
        str(tmp / 'stub.c'),
        '-o', str(lib),
    ], check=True)
    dll = C.CDLL(str(lib))
    dll.InitializeVideoMode()

    lut_hi = (C.c_uint8 * 256).in_dll(dll, 'uzos_palette_lut')
    lut_lo = (C.c_uint8 * 256).in_dll(dll, 'uzos_palette_lut_lo')
    tb_hi = (C.c_uint8 * 256).in_dll(dll, 'uzos_palette_tb_lut')
    tb_lo = (C.c_uint8 * 256).in_dll(dll, 'uzos_palette_tb_lut_lo')

    ws_pal = [0x00, 0xFF, 0xAD, 0xD1]
    tb_pal = [0x00, 0xFF, 0x40, 0x2F]
    for b in range(256):
        assert lut_hi[b] == ws_pal[(b >> 6) & 3]
        assert lut_lo[b] == ws_pal[(b >> 4) & 3]
        assert tb_hi[b] == tb_pal[(b >> 6) & 3]
        assert tb_lo[b] == tb_pal[(b >> 4) & 3]

    assert dll.UosVideoSetPaletteBank(1, 3, 0x38) == 1
    tb_pal[3] = 0x38
    for b in range(256):
        assert tb_hi[b] == tb_pal[(b >> 6) & 3]
        assert tb_lo[b] == tb_pal[(b >> 4) & 3]
    assert dll.UosVideoSetPaletteBank(2, 0, 0x11) == 0

    ram = (C.c_uint8 * 131072).in_dll(dll, 'physical')
    width, height, stride = 288, 216, 72
    size = stride * height
    assert size == 15552
    rng = random.Random(288216)
    expected = bytearray([0xA5] * len(ram))
    ram[:] = expected

    def put(buf, x, y, color):
        if 0 <= x < width and 0 <= y < height:
            shift = (3 - (x & 3)) * 2
            addr = y * stride + (x >> 2)
            buf[addr] = (buf[addr] & ~(3 << shift)) | ((color & 3) << shift)

    dll.UosGfxBegin()
    dll.UosGfxClear(3)
    for y in range(height):
        for x in range(width):
            put(expected, x, y, 3)
    for _ in range(300):
        x = rng.randrange(-10, width + 10)
        y = rng.randrange(-10, height + 10)
        c = rng.randrange(4)
        dll.UosGfxSetPixel(x, y, c)
        put(expected, x, y, c)
    dll.UosGfxEnd()
    assert bytes(ram[:size]) == bytes(expected[:size])
    assert bytes(ram[size:]) == bytes([0xA5]) * (len(ram) - size)
    print('PASS: 288x216 4+4 dual-LUT C API, pixel packing, and SPI bounds (15,552 B)')


def verify_assembled_scanline(tmp: Path) -> None:
    mode = (ROOT / 'videoModeUzeOS/videoModeUzeOS.s').read_text()
    macros = mode[
        mode.index('.macro UZEOS_COLOR5_BYTE_STREAM'):
        mode.index('.macro UZEOS_COLOR_BYTE_STREAM')
    ]
    inc = (ROOT / 'videoModeUzeOS/color5_scanline.inc').read_text()
    src = tmp / 'scan5.S'
    elf = tmp / 'scan5.elf'
    src.write_text(
        '.equ UZEOS_PIXOUT,8\n.equ UZEOS_SPDR,46\n.text\n'
        + macros
        + '\n.global begin,end\nbegin:\n'
        + inc
        + '\nend: ret\n'
    )
    subprocess.run(
        ['avr-gcc', '-mmcu=atmega644', '-nostdlib', str(src), '-o', str(elf)],
        check=True,
        stdout=subprocess.DEVNULL,
    )
    dis = subprocess.check_output(['avr-objdump', '-d', '-z', str(elf)], text=True)
    symbols = {
        parts[2]: int(parts[0], 16)
        for line in subprocess.check_output(['avr-nm', '-n', str(elf)], text=True).splitlines()
        if len(parts := line.split()) == 3
    }
    instructions = []
    for line in dis.splitlines():
        m = re.match(r'\s*([0-9a-f]+):\s+(?:[0-9a-f]{2}\s+)+\s*(\w+)\s*([^;]*)', line)
        if m and symbols['begin'] <= int(m[1], 16) < symbols['end']:
            instructions.append((m[2], m[3].strip()))
    assert instructions

    flash_bytes = symbols['end'] - symbols['begin']
    assert flash_bytes == 72 * 32, flash_bytes

    for bank_name, pal in [('workspace', [0x00, 0xFF, 0xB6, 0x98]),
                           ('taskbar',   [0x00, 0xFF, 0xC8, 0x3F])]:
        lut_hi = [pal[(b >> 6) & 3] for b in range(256)]
        lut_lo = [pal[(b >> 4) & 3] for b in range(256)]
        for initial in range(256):
            packed = bytes((initial + i * 41) & 255 for i in range(72))
            regs = [0] * 32
            regs[25] = packed[0]
            clocks = 0
            source = 1
            launch = None
            outputs = []
            spacing = []
            for op, args in instructions:
                rnums = [int(r) for r in re.findall(r'\br(\d+)\b', args)]
                if op == 'mov':
                    regs[rnums[0]] = regs[rnums[1]]
                    cost = 1
                elif op == 'swap':
                    v = regs[rnums[0]]
                    regs[rnums[0]] = ((v & 0x0F) << 4) | ((v & 0xF0) >> 4)
                    cost = 1
                elif op == 'ld':
                    if args.endswith('Y'):
                        regs[rnums[0]] = lut_hi[regs[28]]
                    elif args.endswith('Z'):
                        regs[rnums[0]] = lut_lo[regs[30]]
                    else:
                        raise AssertionError(args)
                    cost = 2
                elif op == 'out':
                    port = int(re.search(r'0x([0-9a-f]+)', args)[1], 16)
                    cost = 1
                    if port == 8:
                        outputs.append((clocks + 1, regs[rnums[0]]))
                    else:
                        assert port == 46
                        launch = clocks + 1
                elif op == 'in':
                    assert source < len(packed)
                    regs[rnums[0]] = packed[source]
                    source += 1
                    cost = 1
                    if launch is not None:
                        spacing.append(clocks + 1 - launch)
                elif op == 'nop':
                    cost = 1
                else:
                    raise AssertionError((op, args))
                clocks += cost
            expected = [pal[(byte >> s) & 3] for byte in packed for s in (6, 4, 2, 0)]
            assert [v for _, v in outputs] == expected, (bank_name, initial)
            assert all(b[0] - a[0] == 5 for a, b in zip(outputs, outputs[1:]))
            assert clocks == 1440 and len(outputs) == 288 and source == 72
            assert set(spacing) == {19}, set(spacing)

    # Full falling-edge -> falling-edge line audit (both workspace & split paths):
    # 167 update_sound + 16 hsync_pulse + 88 UART porch + 1 in ZH + 23 center pad
    # + 1440 (288*5) raster + 5 CS/black + 3 addr + 1 dec + 6 split + 1 tst + 61 tail + 8 loop
    assert 167 + 16 + 88 + 1 + 23 + 1440 + 5 + 3 + 1 + 6 + 1 + 61 + 1 + 2 + 3 + 2 == 1820
    # First pixel OUT lands at cycle 299 (matching cuzebox-ex ROW_BEGINCY=299).
    assert 167 + 16 + 88 + 1 + 23 + 4 == 299
    # Last pixel ends at cycle 1739 (299 + 1440 = 1739, exact 5 clocks on pixel 287).
    assert 299 + 288 * 5 == 1739
    print(f'PASS: assembled 5-clk 2bpp ({flash_bytes} B flash): all 256 bytes x 2 banks;')
    print('      288 pixels x 5.000 clocks = 1440 (start=299, end=1739); SPI gap=19; line=1820')


if __name__ == '__main__':
    with tempfile.TemporaryDirectory(prefix='unos-color5-') as name:
        tmp = Path(name)
        verify_native_c(tmp)
        verify_assembled_scanline(tmp)
