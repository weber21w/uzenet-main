#!/usr/bin/env python3
"""Build the Uzebox assets for FireFighter.

  data/tiles.png      (hand drawn source art: font, title, 12x16 objects)
  levels/levelNNN.txt (20x11 text maps)
     ->  data/gfx.png     sheet fed to gconvert (font, then one strip of objects)
         data/gconvert.xml its gconvert settings (the map width follows the strip)
         data/title.png   title picture, its own sheet (avr-gcc caps an array at 32K)
         data/shapes.h    shape ids, in the same order as the object strip
         data/levels.inc  level maps
         data/icon.raw    16x16 RGBA icon for packrom

Objects missing from tiles.png (pipe corners, broken crate, door, worker,
firefighter facing up/down, and water) are generated here. To replace one with hand drawn art, change its entry
in build_objects().
"""
import itertools, math, re, os
from PIL import Image

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
def path(*p): return os.path.join(ROOT, *p)

W, H = 12, 16
NUM_LEVELS = 12
LEVEL_W, LEVEL_H = 20, 11
OBJ_Y = 136                      # first 12x16 object in tiles.png

src = Image.open(path('data', 'tiles.png')).convert('RGB')

def art(n):
    return src.crop((0, OBJ_Y + n*H, W, OBJ_Y + n*H + H))

def blank():
    return Image.new('RGB', (W, H))

def corner(vert, horz):
    """Mitre the vertical and horizontal pipes into a corner piece."""
    ud, lr, out = art(8), art(10), blank()
    for y in range(H):
        for x in range(W):
            u, v = (x + .5)/W, (y + .5)/H
            if horz == 'L': u = 1 - u
            # v > u: the half holding the vertical arm of a "down" corner
            use_ud = (v > u) if vert == 'D' else (v < 1 - u)
            out.putpixel((x, y), (ud if use_ud else lr).getpixel((x, y)))
    return out

def broken_crate():
    out = art(19)
    cracks = [(5,1),(6,2),(5,3),(4,4),(5,5),(6,6),(7,7),(6,8),(5,9),(5,10),(6,11),(7,12),(6,13),(6,14),
              (3,4),(2,5),(1,6),(8,7),(9,6),(10,6),(11,5),(4,10),(3,11),(2,11),(8,12),(9,13),(0,6),
              (4,5),(7,8),(5,11),(0,0),(1,0),(0,1),(11,15),(10,15),(11,14),(7,1),(6,1),(8,0),(7,0)]
    for p in cracks: out.putpixel(p, (36, 0, 0))     # not black, which shows the floor
    return out

def door():
    out = blank()
    for y in range(H):
        for x in range(W):
            if x in (0, W-1) or y == 0: c = (182, 182, 170)      # frame
            elif x in (1, W-2) or y == 1: c = (73, 36, 0)
            else:
                c = (146, 73, 0)
                if x in (3, 8) and (3 <= y <= 6 or 9 <= y <= 13): c = (109, 36, 0)
                if 3 <= x <= 8 and y in (3, 6, 9, 13): c = (109, 36, 0)
            out.putpixel((x, y), c)
    for p in ((9, 7), (9, 8)): out.putpixel(p, (255, 219, 0))    # knob
    return out

PAL = {'.': (0,0,0), 'h': (109,73,0), 's': (255,182,85), 'r': (182,0,0), 'g': (0,146,0),
       'G': (73,255,85), 'p': (36,73,170), 'w': (255,255,255),
       # firefighter colors, taken from his side views in tiles.png
       'R': (255,0,0), 'e': (218,0,0), 'c': (182,0,0), 'i': (145,0,0), 'y': (255,255,0),
       'k': (218,145,145), 'b': (109,72,0), 'v': (218,218,218), 'q': (182,182,145),
       'n': (255,182,0), 'x': (255,255,145), 'o': (218,109,0)}
WORKER_A = """
....hhhh....
s...hssh...s
s...ssss...s
gg..srrs..gg
.gg..ss..gg.
..gggggggg..
...gGGGGg...
...gGGGGg...
...gGGGGg...
...gggggg...
...pppppp...
...pp..pp...
...pp..pp...
..pp....pp..
..pp....pp..
.www....www."""
WORKER_B = """
....hhhh....
....hssh....
....ssss....
....srrs....
.....ss.....
..gggggggg..
.gggGGGGggg.
gg.gGGGGg.gg
s..gGGGGg..s
s..gggggg..s
...pppppp...
....pppp....
....pppp....
....pppp....
....pppp....
...wwwwww..."""
# The firefighter facing down(towards the player) and up(away)
FIREFIGHTER_DOWN = """
....RRRR....
...ReRReR...
..iRRyyRRi..
.iiiiiiiiii.
...kkkkkk...
...kbkkbk...
...kkkkkk...
..cceeeecc..
.ceccvvccec.
.ceyyvvyyec.
.kceevveeck.
..ccevvecc..
..cic..cic..
..cic..cic..
..cic..cic..
.xnxo..oxnx."""
FIREFIGHTER_UP = """
...vv.......
...vvRRR....
..iRRRRRRi..
.iiiiiiiiii.
...cccccc...
..cqvvvvqc..
.ccqvqqvqcc.
.ccqvqqvqcc.
.cyqvvvvqyc.
.cyyyyyyyyc.
.k.ceeeec.k.
..cceeeecc..
..cic..cic..
..cic..cic..
..cic..cic..
.xnxo..oxnx."""

def barrel():
    """The barrel was drawn over a grey floor: clear that to the black room floor"""
    out = art(20)
    floor = {(68,85,133), (148,154,172), (96,104,104), (80,88,88), (163,172,206)}
    todo = [(x, y) for x in range(W) for y in range(H) if x in (0, W-1) or y in (0, H-1)]
    while todo:
        x, y = todo.pop()
        if 0 <= x < W and 0 <= y < H and out.getpixel((x, y)) in floor:
            out.putpixel((x, y), (0, 0, 0))
            todo += [(x+1, y), (x-1, y), (x, y+1), (x, y-1)]
    return out

def pixels(text):
    out = blank()
    for y, row in enumerate(text.split()):
        for x, ch in enumerate(row): out.putpixel((x, y), PAL[ch])
    return out

# 8 directions, clockwise from north. Must match dir_x/dir_y in FireFighter.c
DIRS = [(0,-1),(1,-1),(1,0),(1,1),(0,1),(-1,1),(-1,0),(-1,-1)]
def water_cells(d):
    """The near cell then 3 far cells. Must match spray_dir() in FireFighter.c"""
    dx, dy = d
    if dx and dy: return [(dx,dy), (2*dx,dy), (dx,2*dy), (2*dx,2*dy)]
    px, py = abs(dy), abs(dx)
    return [(dx,dy)] + [(2*dx + k*px, 2*dy + k*py) for k in (-1, 0, 1)]

def water(d, cell, frame=0):
    """Each cell is a window on one continuous cone, so neighbours line up.
    Frame 1 moves the drops half a ring further out"""
    out = blank()
    base = math.atan2(d[1], d[0])
    for y in range(H):
        for x in range(W):
            wx, wy = cell[0] + (x + .5)/W - .5, cell[1] + (y + .5)/H - .5
            r = math.hypot(wx, wy)
            a = (math.atan2(wy, wx) - base + math.pi) % (2*math.pi) - math.pi
            lane = a / 0.125
            if abs(a) > (0.47 if d[0] and d[1] else 0.60) or not .45 < r < 2.75: continue
            n = round(lane)
            edge = abs(lane - n)
            phase = (r*2.6 + (n*0.37) % 1 - frame*.5) % 1
            width = 0.48 - 0.11*r
            if edge > width or phase > 0.78 - 0.1*r: continue
            c = (255,255,255) if phase > .5 else (146,219,255) if phase > .22 else (36,109,255)
            out.putpixel((x, y), c)
    return out

# The floor: the metal grating(tile 16 of tiles.png) darkened, so it stays behind
# everything on it. Black pixels of the objects that stand on the floor show it.
FLOOR_LEVEL = 0.35
NO_FLOOR = ('VOID', 'WALL', 'EXIT1', 'EXIT2', 'DOOR', 'EXIT_LEFT', 'EXIT_RIGHT', 'FLOOR_SHADOW')

def floor():
    return art(16).point(lambda v: int(v*FLOOR_LEVEL))

def on_floor(im):
    out, f = im.copy(), floor()
    for y in range(H):
        for x in range(W):
            if im.getpixel((x, y)) == (0, 0, 0): out.putpixel((x, y), f.getpixel((x, y)))
    return out

def floor_shadow():
    """Floor just below a wall: the wall's shadow darkens its top rows"""
    out, f = blank(), floor()
    for y in range(H):
        k = (0, 0, 0, 0.35, 0.7)[y] if y < 5 else 1
        for x in range(W):
            out.putpixel((x, y), tuple(int(v*k) for v in f.getpixel((x, y))))
    return out

# An exit sign 2 objects wide, for 'E' with 'e' to its right. A lone 'E' keeps the small sign
EXIT_SIGN = """
dddddddddddddddddddddddd
d......................d
d..wwww.w..w.www.www...d
d..w....w..w..w...w....d
d..www...ww...w...w....d
d..w....w..w..w...w....d
d..wwww.w..w.www..w....d
d......................d
d......ww..............d
d......ww.......w......d
d....www.w......ww.....d
d...w.ww.....wwwwww....d
d....w.w........ww.....d
d...w...w.......w......d
d..w...................d
dddddddddddddddddddddddd"""
def exit_sign(half):
    out = blank()
    for y, row in enumerate(EXIT_SIGN.split()):
        for x, ch in enumerate(row[half*W:half*W + W]):
            out.putpixel((x, y), {'d': (146,0,0), '.': (255,0,0), 'w': (255,255,255)}[ch])
    return out

def build_objects():
    o = raw_objects()
    return [(n, im if n in NO_FLOOR else on_floor(im)) for n, im in o]

def raw_objects():
    o = [('BLANK', blank()),
         ('FIRE_SM', art(0)), ('FIRE_MD', art(1)), ('FIRE_LG', art(2)),
         ('VALVE_OPEN', art(6)), ('VALVE_CLOSED', art(7)),
         # each broken pipe must directly follow its intact version
         ('PIPE_UP_DOWN', art(8)), ('PIPE_BROKEN_UP_DOWN', art(9)),
         ('PIPE_LEFT_RIGHT', art(10)), ('PIPE_BROKEN_LEFT_RIGHT', art(11)),
         ('PIPE_DOWN_RIGHT', corner('D','R')), ('PIPE_DOWN_LEFT', corner('D','L')),
         ('PIPE_UP_LEFT', corner('U','L')), ('PIPE_UP_RIGHT', corner('U','R')),
         ('GASLEAK_UP', art(12)), ('GASLEAK_DOWN', art(13)),
         ('GASLEAK_RIGHT', art(14)), ('GASLEAK_LEFT', art(15)),
         ('WALL', art(18)), ('CRATE', art(19)), ('CRATE_BROKEN', broken_crate()),
         ('OIL', barrel()), ('AX', art(21)), ('EXIT1', art(22)), ('EXIT2', art(22)),
         ('DOOR', door()),
         # in the order of ply_dir: left, right, up, down
         ('FIREFIGHTER_LEFT', art(24)), ('FIREFIGHTER_RIGHT', art(23)),
         ('FIREFIGHTER_UP', pixels(FIREFIGHTER_UP)), ('FIREFIGHTER_DOWN', pixels(FIREFIGHTER_DOWN)),
         ('CIVILIAN', pixels(WORKER_A)), ('CIVILIAN_MOVED', pixels(WORKER_A)),
         ('VOID', blank())]     # drawn for empty spots outside the building
    for i, d in enumerate(DIRS):
        for k, cell in enumerate(water_cells(d)):
            o.append(('WATER' if i == k == 0 else None, water(d, cell)))
    # second animation frames and other looks of a spot: only ever drawn, never stored in the level grid
    o += [('FRAME2_FIRE_SM', art(3)), ('FRAME2_FIRE_MD', art(4)), ('FRAME2_FIRE_LG', art(5)),
          ('FRAME2_CIVILIAN', pixels(WORKER_B)),
          ('EXIT_LEFT', exit_sign(0)), ('EXIT_RIGHT', exit_sign(1)), ('FLOOR_SHADOW', floor_shadow())]
    # the water's second frame, in the same order as the first
    o += [('FRAME2_WATER' if i == k == 0 else None, water(d, cell, 1))
          for i, d in enumerate(DIRS) for k, cell in enumerate(water_cells(d))]
    # player 2, in the same order as player 1
    p1 = o.index(next(e for e in o if e[0] == 'FIREFIGHTER_LEFT'))
    o += [(n.replace('FIREFIGHTER', 'FIREFIGHTER2'), player2(im)) for n, im in o[p1:p1+4]]
    return o

def save_png8(im, name):
    """gconvert wants PNG-8, and takes the palette index as the Uzebox BBGGGRRR color"""
    q = lambda v, n: (v*n + 127)//255
    out = Image.new('P', im.size)
    out.putpalette([c for i in range(256) for c in
                    ((i & 7)*255//7, (i >> 3 & 7)*255//7, (i >> 6)*255//3)])
    out.putdata([q(r, 7) | q(g, 7) << 3 | q(b, 3) << 6 for r, g, b in im.getdata()])
    out.save(path('data', name))

# The game prints only ' ' to '^'(the high score cursor), so the lowercase
# letters and the rest of the font in tiles.png are left out
FONT_GLYPHS = ord('^') - ord(' ') + 1

def player2(im):
    """Player 2 wears blue: the red of the suit becomes blue"""
    out = im.copy()
    for y in range(im.height):
        for x in range(im.width):
            r, g, b = im.getpixel((x, y))
            if r >= 100 and g < 60 and b < 60:
                out.putpixel((x, y), (0, int(r*.45), min(255, int(r*1.1))))
    return out

# The title photo is almost all different tiles(22K of flash). Merging the most
# alike ones, in places where few tiles change, frees room at little visible cost
TITLE_TILES = 315

def merge_tiles(im, target):
    import numpy as np
    q = lambda v, n: (v*n + 127)//255
    a = np.asarray(im.convert('RGB')).astype(int)
    a = np.stack([q(a[..., 0], 7)*255//7, q(a[..., 1], 7)*255//7, q(a[..., 2], 3)*255//3], -1)
    h, w = a.shape[0]//8, a.shape[1]//6
    cells = a[:h*8, :w*6].reshape(h, 8, w, 6, 3).swapaxes(1, 2).reshape(h*w, -1)
    uniq, inv, count = np.unique(cells, axis=0, return_inverse=True, return_counts=True)
    inv = inv.reshape(-1)
    count = count.astype(float)
    dist = ((uniq[:, None, :].astype(float) - uniq[None, :, :])**2).sum(-1)
    owner = np.arange(len(uniq))  # the tile each one is drawn as
    alive = np.ones(len(uniq), bool)
    while alive.sum() > target:
        # cost of drawing all of tile j as tile i
        cost = dist * count[None, :]
        cost[:, ~alive] = cost[~alive, :] = np.inf
        np.fill_diagonal(cost, np.inf)
        i, j = np.unravel_index(np.argmin(cost), cost.shape)
        owner[owner == j] = i
        count[i] += count[j]
        alive[j] = False
    out = uniq[owner[inv]].reshape(h, w, 8, 6, 3).swapaxes(1, 2).reshape(h*8, w*6, 3)
    return Image.fromarray(out.astype('uint8'))

def main():
    objs = build_objects()
    sheet = Image.new('RGB', (len(objs)*W, 8 + H))
    sheet.paste(src.crop((0, 0, FONT_GLYPHS*W//2, 8)), (0, 0))
    for i, (_, im) in enumerate(objs): sheet.paste(im, (i*W, 8))
    save_png8(sheet, 'gfx.png')
    title = Image.new('RGB', (210, 128))
    title.paste(src.crop((0, 8, 208, 136)), (1, 0))
    save_png8(merge_tiles(title, TITLE_TILES), 'title.png')

    # the object map is as wide as the strip, so it changes when objects are added
    with open(path('data', 'gconvert.xml'), 'w') as f:
        f.write('''<?xml version="1.0" ?>
<!-- Generated by tools/make_assets.py -->
<gfx-xform version="1">
    <!-- gfx.png is generated from tiles.png by tools/make_assets.py.
         The font is the first row: glyphs ' ' to '^'(tiles 0-62). -->
    <input file="../data/gfx.png" type="png" tile-width="6" tile-height="8" />
    <output file="../data/graphics.inc">
        <tiles var-name="tile_data"/>
        <maps pointers-size="16">
            <map var-name="map_objects" left="0" top="1" width="%d" height="2"/>
        </maps>
    </output>
</gfx-xform>
''' % (len(objs)*2))

    with open(path('data', 'shapes.h'), 'w') as f:
        f.write('/* Generated by tools/make_assets.py */\n#ifndef _SHAPES_H\n#define _SHAPES_H\n\n')
        for i, (name, _) in enumerate(objs):
            if name: f.write('#define %-24s%d\n' % (name, i))
        f.write('#define %-24s%d\n\n#endif\n' % ('NUM_OBJECTS', len(objs)))

    # Levels are run-length coded: each byte is a run of 1-8 spots(top 3 bits)
    # of one symbol(low 5 bits): 0 empty, 1+ the n'th of level_chars[] in
    # FireFighter.c, LEVEL_START_SYMBOL the firefighter
    code = open(path('', 'FireFighter.c')).read()
    chars = re.search(r'#define level_chars "([^"]*)"', code).group(1)
    sym = {' ': 0, 'F': 31}
    sym.update({c: i+1 for i, c in enumerate(chars)})
    data, starts = [], []
    for n in range(1, NUM_LEVELS + 1):
        with open(path('levels', 'level%03d.txt' % n)) as l:
            rows = [r.rstrip('\n').ljust(LEVEL_W) for r in l.readlines()[:LEVEL_H]]
        assert len(rows) == LEVEL_H and all(len(r) == LEVEL_W for r in rows), n
        text = ''.join(rows)
        assert text.count('F') == 1 and not set(text) - set(sym), (n, set(text) - set(sym))
        starts.append(len(data))
        for c, run in itertools.groupby(text):
            run = len(list(run))
            while run:
                k = min(run, 8)
                data.append((k-1) << 5 | sym[c])
                run -= k
    with open(path('data', 'levels.inc'), 'w') as f:
        f.write('/* Generated by tools/make_assets.py from levels/ */\n#define NUM_LEVELS %d\n' % NUM_LEVELS)
        f.write('#define LEVEL_START_SYMBOL 31\n')
        f.write('const u16 levels_start[NUM_LEVELS] PROGMEM = {%s};\n' % ','.join(map(str, starts)))
        f.write('const u8 levels_data[] PROGMEM = {\n')
        for i in range(0, len(data), 20):
            f.write('\t' + ''.join('%d,' % v for v in data[i:i+20]) + '\n')
        f.write('};\n')

    icon = Image.new('RGBA', (16, 16), (0, 0, 0, 255))
    icon.paste(art(2), (4, 0)); icon.paste(art(23).crop((0, 0, 10, 16)), (0, 0))
    open(path('data', 'icon.raw'), 'wb').write(icon.tobytes())

if __name__ == '__main__':
    main()
