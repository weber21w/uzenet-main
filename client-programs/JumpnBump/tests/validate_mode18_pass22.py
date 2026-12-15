#!/usr/bin/env python3
"""Pass 22: original-physics parity, flash background restore, direct row
compositor, flash palettes, gib particles and pointer-animated spring."""
import re
from pathlib import Path
from PIL import Image
ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / 'data'
mk = (ROOT / 'default' / 'Makefile').read_text()
game = (ROOT / 'JumpnBump.c').read_text()
mode = (ROOT / 'rcproam_spivram_mode.c').read_text()
inc = (DATA / 'mode18_exact_bg.inc').read_text()
gibs = (DATA / 'mode18_gibs.inc').read_text()

for flag in ('M18_FLASH_BG_FETCH ?= 1', 'M18_FAST_ROW_COMPOSITE ?= 1',
             'M18_SPRITE_PALETTE_PGM ?= 1', 'M18_PARTICLES ?= 1', 'M18_MAX_PARTICLES ?= 5'):
    assert flag in mk, flag
assert 'void m18_fetch_bg_rows(u8 tx, u8 ty, u8 py0, u8 count, u8 *dst)' in game
assert 'M18SetParticles(jnb_gibs, n, (u8)sizeof(gib_t));' in game
assert 'jnb_update_spring_vram();' in game

def arr(text, name):
    m = re.search(name + r'\[[^\]]*\] PROGMEM = \{(.*?)\};', text, re.S)
    return [int(x, 16) for x in re.findall(r'0x[0-9A-Fa-f]+', m.group(1))]

rows = arr(inc, 'jnb_exact_row_pixels')
tr = arr(inc, 'jnb_exact_tilerows_packed')
spring = arr(inc, 'jnb_spring_tile_ids')
assert len(spring) == 36

def rid(tile, ry):
    i = tile * 8 + ry
    b = (i >> 1) * 3
    return (tr[b] | ((tr[b + 1] & 15) << 8)) if i % 2 == 0 else ((tr[b + 1] >> 4) | (tr[b + 2] << 4))

def rgb332(r, g, b):
    return ((b >> 6) << 6) | ((g >> 5) << 3) | (r >> 5)

# Spring frames: bg.png with the original objects.pcx spring frame drawn at
# (144 - hotspot_x, 224 - hotspot_y) must decode exactly from the row VRAM.
bg = Image.open(DATA / 'resources' / 'png' / 'bg.png').convert('RGB')
obj = Image.open(DATA / 'resources' / 'pcx' / 'objects.pcx')
pal = obj.getpalette()
RECTS = [(0, 0, 17, 7, 0, 3), (32, 0, 17, 8, 0, 4), (64, 0, 17, 12, 0, 8),
         (96, 0, 17, 10, 0, 6), (128, 0, 17, 8, 0, 4), (160, 0, 17, 7, 0, 3)]
for f, (x, y, w, h, hx, hy) in enumerate(RECTS):
    ox, oy = 144 - hx, 224 - hy
    for cy in range(2):
        for cx in range(3):
            tile = spring[f * 6 + cy * 3 + cx]
            for ry in range(8):
                got = rows[rid(tile, ry) * 8: rid(tile, ry) * 8 + 8]
                for xx in range(8):
                    X, Y = (18 + cx) * 8 + xx, (27 + cy) * 8 + ry
                    want = rgb332(*bg.getpixel((X, Y)))
                    if ox <= X < ox + w and oy <= Y < oy + h:
                        i = obj.getpixel((x + X - ox, y + Y - oy))
                        if i:
                            want = rgb332(*pal[i * 3:i * 3 + 3])
                    assert got[xx] == want, (f, cx, cy, xx, ry)

assert '#define JNB_GIB_TEMPLATE_COUNT 12' in gibs
assert 'm18_particle_palettes[4]' in gibs
assert 'M18_PARTICLE_TMPL(p->tmpl)' in mode
print('Mode 18 Pass 22 parity/perf/objects validation: PASS')
print('  spring: 6 frames x 3x2 cells decode exactly (bg.png + objects.pcx)')
print('  gibs: 4 flesh + 8 fur templates; fur recoloured via rabbit palettes')
print('  background restore from flash; direct <=16 px row compositor')

# ---------------------------------------------------------------------------
# Static six-clock audit of the 16-bit exact-row raster loops.  Every pixel
# slot (label ..._pN) must take exactly 6 clocks on every path that stays in
# the loop.  Passes 18-21 had a 7-clock ROM p4 (lines ran 1850 clocks; HSync
# lost) and a RAM p5/p6 that clobbered X before pixel 7.
asm = (ROOT / 'videoModeRcProAm' / 'videoModeRcProAmSpiVram.s').read_text()
rv16 = asm[asm.index('#if M18_ROW_VRAM16\n.global rcproam_vm_aligned_rom_target'):]
rv16 = rv16[:rv16.index('#else')] + asm[asm.index('/* Fine full-tile loop: exact 16-bit row-pointer variant.'):asm.index('#else\n/* ===', asm.index('/* Fine full-tile loop: exact 16-bit row-pointer variant.'))]
CY = {'out': 1, 'in': 1, 'nop': 1, 'dec': 1, 'inc': 1, 'add': 1, 'adc': 1, 'movw': 1,
      'mov': 1, 'ldi': 1, 'lpm': 3, 'ld': 2, 'mul': 2, 'rjmp': 2, 'sub': 1, 'clr': 1}
slots = re.findall(r'^(\.L(?:x_a|f)_\w+_p(\d)):\n((?:(?!\.L)[^\n]*\n)*)', rv16, re.M)
assert len(slots) >= 40, len(slots)
checked = 0
for label, pnum, body in slots:
    ins = [l.split('/*')[0].strip() for l in body.splitlines()]
    ins = [l for l in ins if l and not l.startswith(('FINE_', '#', '*', '/*'))]
    cost = 0
    paths = []
    i = 0
    while i < len(ins):
        op = ins[i].split()[0]
        if op in ('breq', 'brne'):
            paths.append(cost + 2)          # taken: leaves the slot
            cost += 1
        elif op == 'cpse':
            paths.append(cost + 1 + 2)      # not equal: CPSE 1 + RJMP 2
            cost += 2                       # equal: skips the 1-word RJMP
            i += 1
        elif op == 'rjmp' and 'scanline_done' in ins[i]:
            break                           # line end, not a loop slot
        else:
            assert op in CY, (label, op)
            cost += CY[op]
        i += 1
    loop_tail = pnum == '7'                 # p7 fall-through is the line end
    if not loop_tail:
        paths.append(cost)
    for c in paths:
        assert c == 6, (label, c, ins)
    checked += 1
print(f'  raster audit: {checked} exact-row pixel slots are 6 clocks on every in-loop path')
