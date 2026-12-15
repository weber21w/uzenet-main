#!/usr/bin/env python3
from pathlib import Path
import re
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
DATA=ROOT/'data'

def body8(name,text):
    m=re.search(rf'\b{name}\s*\[[^]]*\]\s*PROGMEM\s*=\s*\{{(.*?)\}};',text,re.S)
    if not m: raise SystemExit(f'missing {name}')
    return [int(v,16) for v in re.findall(r'0x([0-9A-Fa-f]{2})',m.group(1))]

def body16(name,text):
    m=re.search(rf'\b{name}\s*\[[^]]*\]\s*PROGMEM\s*=\s*\{{(.*?)\}};',text,re.S)
    if not m: raise SystemExit(f'missing {name}')
    return [int(v,16) for v in re.findall(r'0x([0-9A-Fa-f]{4})',m.group(1))]

def define(name,text):
    m=re.search(rf'#define\s+{name}\s+(\d+)',text)
    if not m: raise SystemExit(f'missing define {name}')
    return int(m.group(1))

def rgb332(r,g,b):
    return ((b>>6)<<6)|((g>>5)<<3)|(r>>5)

bg=(DATA/'gameplay_bg.inc').read_text()
m18=(DATA/'mode18_sprites.inc').read_text()
exact=(DATA/'mode18_exact_bg.inc').read_text()

# Legacy compact assets still regenerate for Mode 3, but they are no longer the
# active Mode-18 background.
hud=body8('jnb_hud_map',bg)
tiles=body8('tile_data',bg)
assert len(hud)==44
assert len(tiles)==207*64

pix=body8('jnb_m18_player_pixels',m18)
mask=body8('jnb_m18_player_masks',m18)
pal=body8('jnb_m18_material_palettes_flash',m18)
assert len(pix)==9*256
assert len(mask)==9*32
assert len(pal)==4*16
# Pass 22: 10 rabbit materials + 4 fur-gib materials share the palettes.
assert define('JNB_M18_MATERIAL_COUNT',m18)==14

# The compressed material sprites must reproduce all 36 original player frames
# exactly after RGB332 conversion, while sharing one geometry/mask bank.
spr=Image.open(DATA/'resources'/'png'/'sprites.png').convert('RGBA')
for color in range(4):
    for local in range(9):
        y0=(color*9+local)*16
        for y in range(16):
            bits=(mask[(local*16+y)*2]<<8)|mask[(local*16+y)*2+1]
            for x in range(16):
                mid=pix[(local*16+y)*16+x]
                r,g,b,a=spr.getpixel((x,y0+y))
                v=rgb332(r,g,b)
                opaque=a>=128 and v not in (0xC7,0xCF)
                assert bool(bits & (0x8000>>x))==opaque
                got=pal[color*16+mid] if mid else 0
                assert got==(v if opaque else 0)

rp=body8('jnb_exact_row_pixels',exact)
packed_map=body8('jnb_exact_tilemap_packed',exact)
packed_rows=body8('jnb_exact_tilerows_packed',exact)
digit=body16('jnb_exact_hud_digit_tiles',exact)
rows=define('JNB_EXACT_BG_ROW_COUNT',exact)
lines=define('JNB_EXACT_SOURCE_LINES',exact)
# Pass 22: 2821 bg.png rows + 51 rows for the six spring-board frames.
assert rows==2872
assert len(rp)==rows*8
assert len(packed_map)==define('JNB_EXACT_TILEMAP_PACKED_BYTES',exact)
assert len(packed_rows)==define('JNB_EXACT_TILEROW_PACKED_BYTES',exact)
assert len(digit)==10
assert lines==264

# Unpacked reference artifacts make exact reconstruction independent of the C
# bit-unpack implementation used by the target.
tilemap_b=(DATA/'mode18_exact_tilemap.bin').read_bytes()
tilerows_b=(DATA/'mode18_exact_tilerows.bin').read_bytes()
tilemap=[tilemap_b[i]|(tilemap_b[i+1]<<8) for i in range(0,len(tilemap_b),2)]
tilerows=[tilerows_b[i]|(tilerows_b[i+1]<<8) for i in range(0,len(tilerows_b),2)]
assert len(tilemap)==define('JNB_EXACT_TILEMAP_CELLS',exact)==44*33
assert len(tilerows)==define('JNB_EXACT_TILEROW_COUNT',exact)
assert max(tilemap)<define('JNB_EXACT_LOGICAL_TILE_COUNT',exact)
assert max(tilerows)<rows

# Binary reference row VRAM stores byte offsets, not link-time pointers.
row_vram=(DATA/'mode18_row_vram.bin').read_bytes()
assert len(row_vram)==44*264*2
for sy in range(lines):
    ty,ry=divmod(sy,8)
    for tx in range(44):
        tid=tilemap[ty*44+tx]
        rid=tilerows[tid*8+ry]
        i=sy*44+tx
        off=row_vram[i*2]|(row_vram[i*2+1]<<8)
        assert off==rid*8

src=Image.open(DATA/'resources'/'png'/'bg.png').convert('RGB')
for sy in range(256):
    ty,ry=divmod(sy,8)
    for tx in range(44):
        tid=tilemap[ty*44+tx]
        rid=tilerows[tid*8+ry]
        got=rp[rid*8:rid*8+8]
        expected=[rgb332(*src.getpixel((tx*8+x,sy))) for x in range(8)]
        assert got==expected

# The original RGB332 playfield still has 820 distinct 8x8 tiles; row sharing
# saves flash without reducing source detail.
seen=set()
for ty in range(32):
    for tx in range(44):
        seen.add(bytes(rgb332(*src.getpixel((tx*8+x,ty*8+y)))
                       for y in range(8) for x in range(8)))
assert len(seen)==820

raw_bytes=define('JNB_EXACT_RAW_PIXELS_BYTES',exact)
row_bytes=define('JNB_EXACT_ROW_VRAM_BYTES',exact)
assert raw_bytes==352*264
assert row_bytes==44*264*2
assert 0x6000+raw_bytes <= 128*1024

print('Mode 18 exact-background asset validation: PASS')
print(f'  bg.png preserved exactly after RGB332: 820 source tiles -> {rows} unique 8-pixel rows')
print(f'  flash rows: {len(rp)} bytes; packed tile map: {len(packed_map)} bytes; packed tile rows: {len(packed_rows)} bytes')
print(f'  SPI pointer VRAM: {row_bytes} bytes; raw restore cache: {raw_bytes} bytes')
print(f'  total SPI background footprint ending at 0x{0x6000+raw_bytes:05x} (<128 KiB)')
