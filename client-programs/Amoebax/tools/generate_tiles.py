#!/usr/bin/env python3
"""Generate the Uzebox tile table from the user-supplied Amoebax sheet.

The first seven 16x16 frames in each colour row are interpreted as:
  1 normal/unconnected
  2 vertical connection (top+bottom)
  3 horizontal connection (left+right)
  4 all four connections
  5 falling/stretch
  6 landing/squish
  7 highlight

All 16 settled-neighbour combinations are assembled without storing 16 whole
metatiles per colour.  Each 8x8 quadrant only needs four source states
(normal, vertical, horizontal, both), so each colour costs 16 tiles rather
than 64. Runtime rendering selects the appropriate quadrant tile from a
4-bit top/right/bottom/left connection mask.

The special row is interpreted as gray garbage, white hard garbage, then the
five user-selected built-in framed preview graphics (red/green/blue/yellow/
purple). Stage backgrounds are now SD-loaded into reserved user RAM tiles.
"""
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
SHEET = ROOT / 'Assets' / 'amoebax_uzebox_sheet.png'
OUT_C = ROOT / 'data' / 'amoebax_tiles.c'
OUT_H = ROOT / 'data' / 'amoebax_tiles.h'
PREVIEW = ROOT / 'Assets' / 'generated_piece_preview.png'
CONNECTION_PREVIEW = ROOT / 'Assets' / 'generated_red_connections.png'

FONT_TILES = 42
BLANK = 0
FONT_BASE = 1

# Five normal colours use compact connected quadrants.
CONNECTED_COLOURS = 5
CONN_TILES_PER_COLOUR = 16       # 4 quadrants * 4 local connection states
CONN_BASE = FONT_BASE + FONT_TILES

# Three complete animation metatiles per normal colour: stretch, squish, glow.
ANIM_FRAMES = 3
ANIM_TILES_PER_COLOUR = ANIM_FRAMES * 4
ANIM_BASE = CONN_BASE + CONNECTED_COLOURS * CONN_TILES_PER_COLOUR

# Special row: gray garbage and white hard garbage are full 16x16 metatiles.
GHOST_BASE = ANIM_BASE + CONNECTED_COLOURS * ANIM_TILES_PER_COLOUR
GHOST_TILES = 4
HARD_BASE = GHOST_BASE + GHOST_TILES
HARD_TILES = 4

# User-selected built-in framed preview cells: special-row frames 53..57.
PREVIEW_BASE = HARD_BASE + HARD_TILES
PREVIEW_TILES_PER_COLOUR = 4
PREVIEW_TILES = CONNECTED_COLOURS * PREVIEW_TILES_PER_COLOUR

ARROW_TILE = PREVIEW_BASE + PREVIEW_TILES
GARBAGE_ICON = ARROW_TILE + 1

# Stage backgrounds live in the .UZE dependency and are loaded into reserved
# Mode 3 user RAM tiles. Keep ROM tile indices for gameplay graphics only.

# Two-frame 16x16 attack orb metasprite (star / circle), four 8x8 hardware
# sprites per frame. Mode 3 treats palette value 0xFE as transparent.
ATTACK_ORB_TILE = GARBAGE_ICON + 1
ATTACK_ORB_FRAMES = 2
ATTACK_ORB_TILES_PER_FRAME = 4
ATTACK_ORB_TILES = ATTACK_ORB_FRAMES * ATTACK_ORB_TILES_PER_FRAME
WELL_BASE = ATTACK_ORB_TILE + ATTACK_ORB_TILES
WELL_TILES = 4
FRAME_BASE = WELL_BASE + WELL_TILES
TILE_COUNT = FRAME_BASE + 6

# Connection mask bits mirror upstream Amoebax::State.
TOP = 1
RIGHT = 2
BOTTOM = 4
LEFT = 8


def rgb332(r, g, b):
    return (b & 0xC0) | ((g & 0xE0) >> 2) | ((r & 0xE0) >> 5)


def decode(v):
    return ((v & 7) * 255 // 7, ((v >> 3) & 7) * 255 // 7,
            ((v >> 6) & 3) * 255 // 3)


def quantized(im):
    out = Image.new('RGB', im.size)
    op = out.load()
    ip = im.load()
    for y in range(im.height):
        for x in range(im.width):
            op[x, y] = decode(rgb332(*ip[x, y]))
    return out


def split4(im16):
    return [
        im16.crop((0, 0, 8, 8)),
        im16.crop((8, 0, 16, 8)),
        im16.crop((0, 8, 8, 16)),
        im16.crop((8, 8, 16, 16)),
    ]


def compose_connection(frames, mask):
    """Compose a 16x16 connection state exactly from the four source frames."""
    out = Image.new('RGB', (16, 16), (0, 0, 0))
    # local state: bit0 = vertical arm, bit1 = horizontal arm.
    local = [
        (1 if mask & TOP else 0) | (2 if mask & LEFT else 0),
        (1 if mask & TOP else 0) | (2 if mask & RIGHT else 0),
        (1 if mask & BOTTOM else 0) | (2 if mask & LEFT else 0),
        (1 if mask & BOTTOM else 0) | (2 if mask & RIGHT else 0),
    ]
    boxes = [(0, 0), (8, 0), (0, 8), (8, 8)]
    for q, state in enumerate(local):
        # source frame 0=normal, 1=vertical, 2=horizontal, 3=both
        out.paste(split4(frames[state])[q], boxes[q])
    return out


sheet = Image.open(SHEET).convert('RGB')
if sheet.size[0] < 7 * 16 or sheet.size[1] < 24 + 6 * 16:
    raise SystemExit(f'unexpected source sheet size {sheet.size}')

tiles = [Image.new('RGB', (8, 8), (0, 0, 0))]
for ty in range(3):
    for tx in range(14):
        glyph=quantized(sheet.crop((tx * 8, ty * 8, tx * 8 + 8, ty * 8 + 8)))
        # Keep all glyph ink in rows 0..6 for a seven-scanline loader.
        # Remove an empty source row, preserving the remaining pixels exactly.
        if any(glyph.getpixel((x,7))!=(0,0,0) for x in range(8)):
            empty=next((y for y in range(8) if all(glyph.getpixel((x,y))==(0,0,0) for x in range(8))),None)
            if empty is None:
                raise ValueError('font glyph needs more than seven ink rows')
            compact=Image.new('RGB',(8,8),(0,0,0))
            dest=0
            for y in range(8):
                if y!=empty:
                    compact.paste(glyph.crop((0,y,8,y+1)),(0,dest)); dest+=1
            glyph=compact
        tiles.append(glyph)

# Logical colour order used by the game: red, blue, green, orange/yellow,
# purple. Source sheet rows are red, green, blue, yellow, purple, special.
source_rows = [0, 2, 1, 3, 4, 5]
colour_frames = []
for srcrow in source_rows:
    y = 24 + srcrow * 16
    colour_frames.append([
        sheet.crop((frame * 16, y, frame * 16 + 16, y + 16))
        for frame in range(7)
    ])

# Connected quadrant bank.  For each quadrant, store normal/vertical/
# horizontal/both. This is sufficient to reconstruct every 4-bit mask.
for logical in range(CONNECTED_COLOURS):
    base_frames = colour_frames[logical][0:4]
    quadrants = [split4(frame) for frame in base_frames]
    for quadrant in range(4):
        for local_state in range(4):
            tiles.append(quadrants[local_state][quadrant])

# Falling/stretch, landing/squish, and highlight frames 5/6/7.
for logical in range(CONNECTED_COLOURS):
    for frame in (4, 5, 6):
        tiles.extend(split4(colour_frames[logical][frame]))

# Special row frame 51 = normal gray garbage; 52 = white hard garbage.
tiles.extend(split4(colour_frames[5][0]))
tiles.extend(split4(colour_frames[5][1]))

# Frames 53..57 have their own white side frame and are intended for the
# four-pair center queue. Source order is red, green, blue, yellow, purple;
# game order is red, blue, green, yellow, purple.
preview_variant = [2, 4, 3, 5, 6]
for v in preview_variant:
    tiles.extend(split4(colour_frames[5][v]))

arrow = Image.new('RGB', (8, 8), (0, 0, 0))
p = arrow.load()
white = (255, 255, 255)
for y, span in [(1, 1), (2, 2), (3, 3), (4, 4), (5, 3), (6, 2)]:
    for x in range(span):
        p[x + 1, y] = white
tiles.append(arrow)

# HUD garbage counter uses the actual gray skull art reduced to one tile.
tiles.append(colour_frames[5][0].resize((8, 8), Image.Resampling.NEAREST))

# Transparent 16x16 attack effect. Frame 0 is a four-point star/burst and
# frame 1 is a bright circular orb. The two frames alternate during flight.
def attack_orb_frames():
    transparent = (192, 224, 192)
    rim = (248, 196, 72)
    core = (248, 248, 236)
    shade = (184, 92, 24)

    star = Image.new('RGB', (16, 16), transparent)
    d = ImageDraw.Draw(star)
    d.polygon([(8,0),(10,5),(15,5),(11,8),(14,14),(8,11),(2,14),(5,8),(0,5),(6,5)], fill=rim)
    d.polygon([(8,3),(9,6),(12,6),(10,8),(11,11),(8,9),(5,11),(6,8),(4,6),(7,6)], fill=core)
    d.rectangle((7,7,8,8), fill=(255,255,255))

    circle = Image.new('RGB', (16, 16), transparent)
    d = ImageDraw.Draw(circle)
    d.ellipse((1,1,14,14), fill=shade)
    d.ellipse((1,0,13,12), fill=rim)
    d.ellipse((4,3,11,10), fill=core)
    d.rectangle((5,3,8,4), fill=(255,255,255))
    return [star, circle]

for frame in attack_orb_frames():
    tiles.extend(split4(frame))

# Dark 16x16 cell grid inside both 6x12 wells, matching the reference's
# visible cell structure while keeping the actual playfield opaque.
well = Image.new('RGB', (16,16), (0,0,0))
wp = well.load()
well_dark = (36,36,28)
well_light = (68,68,52)
for i in range(16):
    wp[i,0] = well_dark
    wp[0,i] = well_dark
    wp[i,15] = well_light
    wp[15,i] = well_light
for i in range(2,14):
    if i not in (7,8):
        wp[i,1] = well_dark
        wp[1,i] = well_dark
tiles.extend(split4(well))

# White outline on an opaque black panel: horizontal, vertical, four corners.
for kind in range(6):
    tile=Image.new('RGB',(8,8),(0,0,0))
    draw=ImageDraw.Draw(tile)
    if kind==0: draw.line((0,3,7,3),fill=white)
    elif kind==1: draw.line((3,0,3,7),fill=white)
    else:
        right=(kind-2)&1
        bottom=(kind-2)>>1
        draw.line((3,3,0 if right else 7,3),fill=white)
        draw.line((3,3,3,0 if bottom else 7),fill=white)
    tiles.append(tile)

assert len(tiles) == TILE_COUNT, (len(tiles), TILE_COUNT)
assert TILE_COUNT <= 256

OUT_H.write_text(f'''#ifndef AMOEBAX_TILES_H\n#define AMOEBAX_TILES_H\n#include <uzebox.h>\n#ifdef __AVR__\n#include <avr/pgmspace.h>\n#endif\n#define AX_TILE_BLANK {BLANK}u\n#define AX_TILE_FONT_BASE {FONT_BASE}u\n#define AX_TILE_CONN_BASE {CONN_BASE}u\n#define AX_TILE_CONN_STRIDE {CONN_TILES_PER_COLOUR}u\n#define AX_TILE_ANIM_BASE {ANIM_BASE}u\n#define AX_TILE_ANIM_STRIDE {ANIM_TILES_PER_COLOUR}u\n#define AX_TILE_GHOST_BASE {GHOST_BASE}u\n#define AX_TILE_HARD_BASE {HARD_BASE}u\n#define AX_TILE_PREVIEW_BASE {PREVIEW_BASE}u\n#define AX_TILE_PREVIEW_STRIDE {PREVIEW_TILES_PER_COLOUR}u\n#define AX_TILE_ARROW {ARROW_TILE}u\n#define AX_TILE_GARBAGE_ICON {GARBAGE_ICON}u\n#define AX_TILE_ATTACK_ORB_BASE {ATTACK_ORB_TILE}u\n#define AX_TILE_ATTACK_ORB AX_TILE_ATTACK_ORB_BASE\n#define AX_TILE_ATTACK_ORB_TILES_PER_FRAME {ATTACK_ORB_TILES_PER_FRAME}u\n#define AX_TILE_ATTACK_ORB_FRAMES {ATTACK_ORB_FRAMES}u\n#define AX_TILE_WELL_BASE {WELL_BASE}u\n#define AX_TILE_COUNT {TILE_COUNT}u\n#define AX_TILE_PIECE_BASE AX_TILE_CONN_BASE\nextern const char amoebax_tiles[] PROGMEM;\n#endif\n''')

with OUT_C.open('w') as f:
    f.write('#include "amoebax_tiles.h"\n\nconst char amoebax_tiles[] PROGMEM = {\n')
    for ti, tile in enumerate(tiles):
        vals = [rgb332(*tile.getpixel((x, y))) for y in range(8) for x in range(8)]
        f.write('    /* %3d */ ' % ti + ','.join(f'0x{v:02x}' for v in vals) + ',\n')
    f.write('};\n')

# Preview the seven source meanings for every logical colour.
preview = Image.new('RGB', (7 * 34, 5 * 34), (0, 0, 0))
for logical in range(CONNECTED_COLOURS):
    for frame in range(7):
        q = quantized(colour_frames[logical][frame]).resize((32, 32), Image.Resampling.NEAREST)
        preview.paste(q, (frame * 34, logical * 34))
quantized(preview).save(PREVIEW)

# 4x4 display of every red connection mask; labels are intentionally tiny and
# only for development inspection, not runtime assets.
red = colour_frames[0][0:4]
conn_preview = Image.new('RGB', (4 * 38, 4 * 42), (0, 0, 0))
draw = ImageDraw.Draw(conn_preview)
for mask in range(16):
    cx = (mask & 3) * 38
    cy = (mask >> 2) * 42
    composed = quantized(compose_connection(red, mask)).resize((32, 32), Image.Resampling.NEAREST)
    conn_preview.paste(composed, (cx, cy))
    draw.text((cx, cy + 33), f'{mask:X}', fill=(255, 255, 255))
conn_preview.save(CONNECTION_PREVIEW)

print(f'generated {TILE_COUNT} tiles ({TILE_COUNT * 64} bytes)')
