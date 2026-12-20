#!/usr/bin/env python3
"""Pass232: race-start banner tiles and layouts.

The banner reuses the track's flash tile set: its tiles take the free IDs
after the track tiles (195..255), so the raster needs no tile-set switch.

Writes:
  assets/banner_tiles.inc   tile pixels (BBGGGRRR, 64 bytes/tile), appended
                            inside rcproam_track_tiles[] by track_assets.c
  assets/banner_tiles.h     tile count + per-state 28x7 layouts (PROGMEM)
  assets/banner_preview.png the three states, for review
"""
from pathlib import Path
import sys, re
R = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(R / 'tools'))

BASE = 195                      # first free tile ID after the track tiles
COLS, ROWS = 28, 7

def q(v, levels): return int(round(v * levels / 255.0))
def enc(c): r, g, b = c; return (q(b, 3) << 6) | (q(g, 7) << 3) | q(r, 7)

BLACK = (0, 0, 0); WHITE = (255, 255, 255); BG = (36, 36, 72)
PANEL = (0, 0, 0); SHADOW = (0, 0, 36); DIM = (73, 73, 85)
RED = (255, 0, 0); AMBER = (255, 219, 0); GREEN = (0, 255, 0)
TEXT = (255, 255, 255); GOTEXT = (0, 255, 0)

FONT = {  # 5x7
    'R': ["11110", "10001", "10001", "11110", "10100", "10010", "10001"],
    'E': ["11111", "10000", "10000", "11110", "10000", "10000", "11111"],
    'A': ["01110", "10001", "10001", "11111", "10001", "10001", "10001"],
    'D': ["11110", "10001", "10001", "10001", "10001", "10001", "11110"],
    'Y': ["10001", "10001", "01010", "00100", "00100", "00100", "00100"],
    'S': ["01111", "10000", "10000", "01110", "00001", "00001", "11110"],
    'T': ["11111", "00100", "00100", "00100", "00100", "00100", "00100"],
    'G': ["01111", "10000", "10000", "10111", "10001", "10001", "01111"],
    'O': ["01110", "10001", "10001", "10001", "10001", "10001", "01110"],
    '!': ["1", "1", "1", "1", "1", "0", "1"],
}

tiles = []          # flash tiles (fill + lamps), IDs from BASE
index = {}
# Reuse identical track artwork before appending any banner-only tiles.
track_bytes = bytes(int(v,16) for v in re.findall(r'0x([0-9a-f]{2})',
    (R/'assets/track_assets.c').read_text().split('#include "banner_tiles.inc"')[0]))[:BASE*64]
track_index = {track_bytes[i*64:(i+1)*64]:i for i in range(BASE)}
def add(px):
    packed = bytes(enc(c) for c in px)
    if packed in track_index: return track_index[packed]
    key = tuple(px)
    if key not in index:
        index[key] = BASE + len(tiles)
        tiles.append(key)
    return index[key]

# Pass236: lettering lives in SPI RAM ("GUI bank"), not in the flash tile
# table. Letter cells are BG tiles in the band map and are overlaid with RAM
# tiles copied from the bank. GUI art IDs are encoded as 0x100+n here.
gui = []
gindex = {}
def gadd(px):
    key = tuple(px)
    if key not in gindex:
        gindex[key] = 0x100 + len(gui)
        gui.append(key)
    return gindex[key]

def solid(c): return add([c] * 64)

def checker():
    return add([WHITE if ((x // 4) + (y // 4)) & 1 else BLACK for y in range(8) for x in range(8)])

# Compact 8x16 lettering lives in the SD GUI bank; READY uses 13 tiles,
# leaving room for the four 2x2 grid cars in the 32-tile pool.
FLASH_GLYPHS = set()
def glyph_tiles(ch, colour):
    """Scale the 5x7 glyph x1/x2 into an 8x16 cell, with a
    one-pixel drop shadow; return [[top tiles],[bottom tiles]]."""
    g = FONT[ch]; w = 8
    cell = [[BG] * w for _ in range(16)]
    sx = 1
    ox = (w - len(g[0]) * sx) // 2; oy = 1
    for pass_, col, dx, dy in ((0, SHADOW, 1, 1), (1, colour, 0, 0)):
        for gy, row in enumerate(g):
            for gx, bit in enumerate(row):
                if bit == '1':
                    for yy in range(2):
                        for xx in range(sx):
                            X = ox + gx * sx + xx + dx; Y = oy + gy * 2 + yy + dy
                            if 0 <= X < w and 0 <= Y < 16: cell[Y][X] = col
    out = [[], []]
    for ty in range(2):
        for tx in range(w // 8):
            px = [cell[ty * 8 + y][tx * 8 + x] for y in range(8) for x in range(8)]
            out[ty].append(add(px) if ch in FLASH_GLYPHS else gadd(px))
    return out

def lamp_tiles(colour):
    # A single 8x8 lamp leaves the other three cells as panel background.
    # Keep decorative countdown art small so race sprites stay in flash.
    cell = [[PANEL] * 8 for _ in range(8)]
    for y in range(8):
        for x in range(8):
            d = (x - 3.5) ** 2 + (y - 3.5) ** 2
            if d <= 2.5 ** 2: cell[y][x] = colour
            if d <= 0.8 ** 2 and colour != DIM: cell[y][x] = WHITE
            if 2.5 ** 2 < d <= 3.5 ** 2: cell[y][x] = DIM if colour != DIM else (36,36,36)
    return [[gadd([cell[y][x] for y in range(8) for x in range(8)]),T_PANEL],[T_PANEL,T_PANEL]]

T_CHK = checker(); T_BG = solid(BG); T_PANEL = solid(PANEL)
LAMP = {k: lamp_tiles(c) for k, c in (('off', DIM), ('red', RED), ('amber', AMBER), ('green', GREEN))}

def layout(word, colour, lamps):
    m = [[T_BG] * COLS for _ in range(ROWS)]
    m[0] = [T_CHK] * COLS; m[6] = [T_CHK] * COLS
    for r in range(1, 5):
        for c in range(1, 11): m[r][c] = T_PANEL
    for i, st in enumerate(lamps):
        t = LAMP[st]; c0 = 2 + i * 3
        for ty in range(2):
            for tx in range(2): m[2 + ty][c0 + tx] = t[ty][tx]
    gl = [glyph_tiles(ch, colour) for ch in word]
    width = sum(len(g[0]) for g in gl)
    c = 12 + (COLS - 12 - width) // 2
    for g in gl:
        for tx in range(len(g[0])):
            m[2][c] = g[0][tx]; m[3][c] = g[1][tx]; c += 1
    return m

STATES = [
    ('READY', layout('READY', TEXT, ['red', 'off', 'off'])),
    ('SET',   layout('SET', TEXT, ['red', 'amber', 'off'])),
    ('GO',    layout('GO!', GOTEXT, ['off', 'off', 'green'])),
]

# Pass236: split each layout into the band map (flash tile IDs only; letter
# cells become plain BG) and a per-state overlay list of (row, col, art).
OVERLAYS = []
for name, m in STATES:
    ov = []
    for r in range(ROWS):
        for c in range(COLS):
            if m[r][c] >= 0x100:
                ov.append((r, c, m[r][c] - 0x100)); m[r][c] = T_BG
    OVERLAYS.append(ov)
BANNER_ART = len(gui)

# Menu font (Pass234's 5x7 column font), pre-expanded to 8x8 tiles: background
# 0x49, ink 0xff at (row, col+1). The menu recolours ink as it copies a tile.
FONT5 = [(126,17,17,17,126),(127,73,73,73,54),(62,65,65,65,34),(127,65,65,34,28),
 (127,73,73,73,65),(127,9,9,9,1),(62,65,73,73,122),(127,8,8,8,127),(65,65,127,65,65),
 (32,64,65,63,1),(127,8,20,34,65),(127,64,64,64,64),(127,2,12,2,127),(127,4,8,16,127),
 (62,65,65,65,62),(127,9,9,9,6),(62,65,81,33,94),(127,9,25,41,70),(70,73,73,73,49),
 (1,1,127,1,1),(63,64,64,64,63),(31,32,64,32,31),(63,64,56,64,63),(99,20,8,20,99),
 (3,4,120,4,3),(97,81,73,69,67),
 (62,81,73,69,62),(0,66,127,64,0),(66,97,81,73,70),(33,65,69,75,49),
 (24,20,18,127,16),(39,69,69,69,57),(60,74,73,73,48),(1,113,9,5,3),
 (54,73,73,73,54),(6,73,73,41,30)]
FONT_BASE = len(gui)
RACE_LAPS = int(re.search(r'RCP_RACE_LAPS (\d+)u', (R/'rcp_race_feedback.h').read_text())[1])
# Checkered HUD glyphs live in SD artwork, leaving flash graphics unchanged.
HUD_CHARS = sorted(set(''.join('FINISH' if lap>RACE_LAPS else (f'FINAL LAP {lap}' if lap==RACE_LAPS else f'LAP {lap} OF {RACE_LAPS}') for lap in range(2,RACE_LAPS+2)))-{' '})
HUD_BASE = FONT_BASE+len(FONT5)
for lap in range(2, RACE_LAPS+2):
    word = ' '+('FINISH' if lap>RACE_LAPS else (f'FINAL LAP {lap}' if lap==RACE_LAPS else f'LAP {lap} OF {RACE_LAPS}'))+' '
    m = [[T_BG]*COLS for _ in range(ROWS)]
    m[0] = [T_CHK]*COLS
    ov = []
    start = (COLS-len(word))//2
    m[0][start:start+len(word)] = [T_PANEL]*len(word)
    for col, ch in enumerate(word, start):
        if ch!=' ':
            art = HUD_BASE+HUD_CHARS.index(ch)
            ov.append((0,col,art))
    STATES.append((word,m)); OVERLAYS.append(ov)
font_raw = []
for cols in FONT5:
    t = [0x49] * 64
    for col, bits in enumerate(cols):
        for row in range(7):
            if bits & (1 << row): t[row * 8 + col + 1] = 0xff
    font_raw.append(t)
for ch in HUD_CHARS:
    cols=FONT5[ord(ch)-ord('A') if ch.isalpha() else 26+int(ch)]
    ink={(col+1,row) for col,bits in enumerate(cols) for row in range(7) if bits&(1<<row)}
    outline={(x+dx,y+dy) for x,y in ink for dx in (-1,0,1) for dy in (-1,0,1)}
    font_raw.append([0xff if (x,y) in ink else 0 for y in range(8) for x in range(8)])
DASH_BASE=len(gui)+len(font_raw)
hud_pixels=[]
for ch in '0123456789PLAS/':
    cols=FONT5[ord(ch)-65 if ch.isalpha() else 26+int(ch)] if ch!='/' else (64,32,16,8,4)
    hud_pixels.append([255 if 1<=x<=5 and y<7 and cols[x-1]&(1<<y) else 0 for y in range(8) for x in range(8)])
hud_pixels += [[0]*64, [255 if ((x//4)+(y//4))&1 else 0 for y in range(8) for x in range(8)]]
hud_bits=[sum((1<<(7-x)) for x in range(8) if t[y*8+x]) for t in hud_pixels for y in range(8)]
(R/'assets/hud_font.inc').write_text('/* 1bpp ROM HUD: 0123456789PLAS/, blank, checker. */\n'+
    '\n'.join('.byte '+','.join(str(v) for v in hud_bits[i:i+8]) for i in range(0,len(hud_bits),8))+'\n')
m=[[T_BG]*COLS for _ in range(ROWS)];m[0]=[T_CHK]*COLS
for a,b in ((1,5),(6,14),(16,22)):m[0][a:b+1]=[T_PANEL]*(b-a+1)
ov=[]
m[0]=[16 if v==T_CHK else 15 for v in m[0]]
for col,tile in ((2,10),(3,1),(7,11),(8,12),(9,10),(10,1),(11,14),(12,3),(17,13),(18,0),(19,0),(20,0)):
    m[0][col]=tile
STATES.append(('DASH',m));OVERLAYS.append(ov)
for seconds in range(1,4):
    m=[[T_BG]*COLS for _ in range(ROWS)];m[0]=[16]*COLS
    m[0][12:15]=[15,seconds,15]
    STATES.append((f'REJOIN {seconds}',m));OVERLAYS.append([])
GUI_SPI = 0x6000
bank = bytearray()
for t in gui: bank += bytes(enc(c) for c in t)
for t in font_raw: bank += bytes(t)
art_count = len(gui) + len(font_raw)
# Pass237: band-map rows for each state (flash tile IDs; letter cells are BG),
# 3 states x 7 rows x 28 bytes, copied SPI->SPI by RcpBannerSetState().
layout_ofs = len(bank)
for _, m in STATES:
    for row in m: bank += bytes(row)
bank += bytes((-len(bank)) % 512)
if len(bank) > 0x2000: raise SystemExit('GUI bank exceeds 8 KiB at 0x6000')
(R / 'assets/gui_bank.bin').write_bytes(bank)
gh = ['#pragma once', '#include <stdint.h>', '#include <avr/pgmspace.h>',
      '/* Generated by tools/build_banner_tiles.py (Pass236).',
      ' * GUI art bank: 64-byte 8bpp tiles appended to RCPROAM.UZE and loaded into',
      ' * SPI RAM at boot. Art n lives at RCP_GUI_SPI + n*64. */',
      f'#define RCP_GUI_SPI        0x{GUI_SPI:04x}UL',
      f'#define RCP_GUI_SECTORS    {len(bank)//512}u',
      f'#define RCP_GUI_SUM16      0x{sum(bank)&0xffff:04x}u',
      f'#define RCP_GUI_ART_COUNT  {art_count}u',
      f'#define RCP_GUI_FONT_BASE  {FONT_BASE}u   /* A..Z, ink 0xff on 0x49 */',
      f'#define RCP_GUI_DASH_BASE {DASH_BASE}u',
      f'#define RCP_GUI_DIGIT_BASE {FONT_BASE+26}u   /* 0..9 */',
      f'#define RCP_GUI_LAYOUT_SPI 0x{GUI_SPI+layout_ofs:04x}UL /* [state][row][28] band-map rows */',
      '#ifdef RCP_GUI_BANNER_OVERLAYS',
      '/* Banner lettering per state: {row<<5|col, art} pairs, row-major. */',
      'static const uint8_t rcp_banner_gui_ofs[RCP_BANNER_STATES+1] PROGMEM={' +
      ','.join(str(sum(len(o) for o in OVERLAYS[:i]) ) for i in range(len(STATES)+1)) + '};',
      'static const uint8_t rcp_banner_gui[][2] PROGMEM={']
for name, ov in zip([n for n, _ in STATES], OVERLAYS):
    gh.append(f'  /* {name} */ ' + (','.join(f'{{{(r<<5)|c},{a}}}' for r, c, a in ov) + ',' if ov else ''))
gh += ['};', '#endif']
(R / 'assets/gui_bank.h').write_text('\n'.join(gh) + '\n')
print('GUI bank', len(gui), 'banner art +', len(font_raw), 'font tiles,', len(bank), 'bytes; overlays', [len(o) for o in OVERLAYS])
if BASE + len(tiles) > 256: raise SystemExit(f'banner needs {len(tiles)} tiles; only {256-BASE} IDs free')

inc = []
for t in tiles:
    b = [enc(c) for c in t]
    for i in range(0, 64, 16): inc.append('    ' + ','.join(f'0x{v:02x}' for v in b[i:i + 16]) + ',')
(R / 'assets/banner_tiles.inc').write_text('/* Generated by tools/build_banner_tiles.py */\n' + '\n'.join(inc) + '\n')
h = ['#pragma once', '#include <stdint.h>', '#include <avr/pgmspace.h>',
     '/* Generated by tools/build_banner_tiles.py (Pass232). Banner tiles occupy',
     ' * track tile IDs from RCP_BANNER_FIRST_TILE; layouts are 7 rows x 28. */',
     f'#define RCP_BANNER_FIRST_TILE {BASE}u', f'#define RCP_BANNER_TILE_COUNT {len(tiles)}u',
     f'#define RCP_BANNER_COLS {COLS}u', f'#define RCP_BANNER_ROWS {ROWS}u',
     '#define RCP_BANNER_READY 0u', '#define RCP_BANNER_SET 1u', '#define RCP_BANNER_GO 2u',
     '#define RCP_BANNER_LAP2 3u', '#define RCP_BANNER_FINISH 5u', '#define RCP_BANNER_HUD 6u', '#define RCP_BANNER_REJOIN 7u',
     f'#define RCP_BANNER_STATES {len(STATES)}u', '#ifndef RCP_BANNER_NO_LAYOUT',
     'static const uint8_t rcp_banner_layout[RCP_BANNER_STATES][RCP_BANNER_ROWS][RCP_BANNER_COLS] PROGMEM={']
for name, m in STATES:
    h.append(f'  {{ /* {name} */')
    for row in m: h.append('    {' + ','.join(str(v) for v in row) + '},')
    h.append('  },')
h.append('};'); h.append('#endif')
(R / 'assets/banner_tiles.h').write_text('\n'.join(h) + '\n')
track_header=R/'assets/track_assets.h'
track_header.write_text(re.sub(r'(RCP_BANNER_FLASH_TILES )\d+u',rf'\g<1>{len(tiles)}u',track_header.read_text()),encoding='utf-8')


# Pass237: the row RLE (banner_layout_rle.h) is gone; layouts live in the GUI bank.

try:
    from PIL import Image
    img = Image.new('RGB', (COLS * 8, (ROWS * 8 + 4) * len(STATES)))
    preview_art = gui + [[((v&7)*255//7, ((v>>3)&7)*255//7, (v>>6)*255//3) for v in t] for t in font_raw]
    for s_, (_, m) in enumerate(STATES):
        art = {(r, c): preview_art[a if a<250 else DASH_BASE+1] for r, c, a in OVERLAYS[s_]}
        for r in range(ROWS):
            for c in range(COLS):
                tile_id = m[r][c]
                t = ([((v,)*3) for v in hud_pixels[tile_id]] if s_>=6 and r==0 else art.get((r, c))) or (tiles[tile_id - BASE] if tile_id>=BASE else
                    [((v&7)*255//7, ((v>>3)&7)*255//7, (v>>6)*255//3)
                     for v in track_bytes[tile_id*64:(tile_id+1)*64]])
                for y in range(8):
                    for x in range(8):
                        img.putpixel((c * 8 + x, s_ * (ROWS * 8 + 4) + r * 8 + y), t[y * 8 + x])
    img.resize((img.width * 3, img.height * 3), Image.NEAREST).save(R / 'assets/banner_preview.png')
except ImportError:
    pass
print('banner flash tiles', len(tiles), 'IDs', BASE, '..', BASE + len(tiles) - 1)
