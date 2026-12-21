#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import re

ROOT = Path(__file__).resolve().parents[1]
GFX = ROOT / "data" / "graphics"
SRC = GFX / "sprites.png"

BG = (218, 0, 218)

PLAYER = {
    BG: 0,
    (36, 0, 0): 1,
    (145, 182, 145): 2,
    (255, 109, 72): 3,
    (218, 218, 218): 4,
    (72, 0, 145): 5,
    (255, 218, 72): 6,
    (109, 72, 218): 7,
    (255, 36, 0): 8,
    (218, 0, 145): 9,
}

DEATH = {
    BG: 0,
    (36, 0, 0): 1,
    (145, 36, 0): 2,
    (255, 36, 0): 3,
    (255, 145, 0): 4,
    (218, 36, 0): 5,
    (255, 182, 0): 6,
}

BOMB = {
    BG: 0,
    (36, 0, 0): 1,
    (36, 36, 72): 2,
    (72, 72, 145): 3,
    (109, 145, 145): 4,
    (145, 145, 218): 5,
    (218, 218, 218): 6,
    (218, 109, 0): 7,
    (255, 182, 0): 8,
    (218, 145, 72): 9,
    (182, 109, 72): 10,
    (218, 36, 0): 11,
}

# Keep the historical pattern numbering so the per-map specialframes.inc files
# continue to work unchanged. Pattern 9 is the only new one needed here.
MIRROR_PATTERNS = [
    (0,0,0,0,0,0), # 0
    (0,1,0,1,0,1), # 1
    (1,1,1,1,1,1), # 2
    (0,0,1,0,1,0), # 3
    (0,0,1,1,0,0), # 4
    (0,0,0,1,1,1), # 5
    (0,0,0,1,0,0), # 6
    (0,0,0,0,0,1), # 7
    (1,1,1,1,0,1), # 8
    (0,1,0,1,0,0), # 9
]
MIRROR_INDEX = {p:i for i,p in enumerate(MIRROR_PATTERNS)}

img = Image.open(SRC).convert("RGB")
if img.size != (128, 264):
    raise SystemExit(f"sprites.png must be 128x264; got {img.size}")


def frame_rgb(index):
    row, col = divmod(index, 8)
    return img.crop((col*16, row*24, col*16+16, row*24+24))


def indexed_frame(index, palette, mirror=False):
    im = frame_rgb(index)
    if mirror:
        im = im.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
    out = []
    for px in im.getdata():
        try:
            out.append(palette[px])
        except KeyError:
            raise SystemExit(f"frame {index}: unexpected color {px}")
    return [out[y*16:(y+1)*16] for y in range(24)]


def tile_hflip(tile):
    return tuple(v for y in range(8) for v in reversed(tile[y*8:(y+1)*8]))


class TileBank:
    def __init__(self):
        self.tiles = []
        self.lookup = {}

    def add(self, tile):
        tile = tuple(tile)
        if not any(tile):
            return None, 0
        flipped = tile_hflip(tile)
        if tile in self.lookup:
            return self.lookup[tile], 0
        if flipped in self.lookup:
            return self.lookup[flipped], 1
        index = len(self.tiles)
        self.tiles.append(tile)
        self.lookup[tile] = index
        return index, 0


def add_frame(bank, matrix):
    refs = []
    flips = []
    for ty in range(3):
        for tx in range(2):
            tile = []
            for y in range(8):
                tile.extend(matrix[ty*8+y][tx*8:tx*8+8])
            idx, flip = bank.add(tile)
            refs.append(0xFF if idx is None else idx)
            flips.append(flip)
    return refs, tuple(flips)


# -------- Player tile bank --------
# These are all authored player frames. Mirrored logical frames are generated
# from these and share 8x8 tiles whenever possible.
PLAYER_SOURCE_FRAMES = sorted(set([
    0,1,2, 8,9,10, *range(16,24),
    24,25,26, 32,33,34, *range(40,46),
    *range(48,54), 56,57,58, *range(64,68),
    72,
]))

pbank = TileBank()
pcache = {}

def player_ref(src, mirror=False):
    key = (src, bool(mirror))
    if key not in pcache:
        pcache[key] = add_frame(pbank, indexed_frame(src, PLAYER, bool(mirror)))
    return pcache[key]

# Prime the non-mirrored authored tiles first to make the generated indices
# deterministic and easy to compare between rebuilds.
for src in PLAYER_SOURCE_FRAMES:
    player_ref(src, False)

# Separate single shadow half-tile used directly by DrawBlock()/victory shadow.
shadow_matrix = indexed_frame(80, PLAYER, False)
shadow_left = []
for y in range(8):
    shadow_left.extend(shadow_matrix[16+y][0:8])
SHADOW_SPRITE, _ = pbank.add(shadow_left)

# -------- Death tiles --------
dbank = TileBank()
dcache = {}

def death_ref(src, mirror=False):
    key = (src, bool(mirror))
    if key not in dcache:
        dcache[key] = add_frame(dbank, indexed_frame(src, DEATH, bool(mirror)))
    return dcache[key]

for src in range(73, 77):
    death_ref(src, False)

# -------- Bomb tiles --------
# Keep four consecutive tiles per bomb frame. A few clipping paths in render.h
# address these directly as FIRSTBOMBSPRITE + frame*4 + quadrant.
bomb_tiles = []
bomb_frame_refs = []
for src in range(77, 80):
    matrix = indexed_frame(src, BOMB, False)
    refs = [0xFF, 0xFF]
    for ty in (1, 2):
        for tx in (0, 1):
            tile = []
            for y in range(8):
                tile.extend(matrix[ty*8+y][tx*8:tx*8+8])
            if not any(tile):
                raise SystemExit(f"bomb frame {src} unexpectedly has an empty quadrant")
            refs.append(len(bomb_tiles))
            bomb_tiles.append(tuple(tile))
    bomb_frame_refs.append((refs, (0,0,0,0,0,0)))

FIRSTDEATHSPRITE = len(pbank.tiles)
FIRSTBOMBSPRITE = FIRSTDEATHSPRITE + len(dbank.tiles)
BLOCK_SPRITE = FIRSTBOMBSPRITE + len(bomb_tiles)
FIRSTSPECIALSPRITE = BLOCK_SPRITE + 3

# -------- Logical frame table --------
logical = []

def add_seq(prefix, sequence):
    start = len(logical)
    for n, (src, mirror) in enumerate(sequence):
        logical.append((f"{prefix}_{n}", src, bool(mirror), "player"))
    return start

WALK_UP_STARTFRAME = add_seq("WALK_UP", [
    (0,0),(1,0),(2,0),(1,0),(0,0),(1,1),(2,1),(1,1)
])
WALK_DOWN_STARTFRAME = add_seq("WALK_DOWN", [
    (8,0),(9,0),(10,0),(9,0),(8,0),(9,1),(10,1),(9,1)
])
WALK_LEFT_STARTFRAME = add_seq("WALK_LEFT", [(x,0) for x in range(16,24)])
WALK_RIGHT_STARTFRAME = add_seq("WALK_RIGHT", [(x,1) for x in range(16,24)])

STUNNEDSTARTFRAME = add_seq("STUNNED", [
    (56,0),(57,0),(58,0),(57,0),(56,0),(57,1),(58,1),(57,1)
])

CARRY_UP_STARTFRAME = add_seq("CARRY_UP", [
    (24,0),(25,0),(26,0),(25,0),(24,0),(25,1),(26,1),(25,1)
])
CARRY_DOWN_STARTFRAME = add_seq("CARRY_DOWN", [
    (32,0),(33,0),(34,0),(33,0),(32,0),(33,1),(34,1),(33,1)
])

# The sheet contains six distinct side-carry poses. They form two four-step
# halves: 0,1,2,1, 3,4,5,4. Right is generated by X-mirroring.
CARRY_LEFT_STARTFRAME = add_seq("CARRY_LEFT", [
    (40,0),(41,0),(42,0),(41,0),(43,0),(44,0),(45,0),(44,0)
])
CARRY_RIGHT_STARTFRAME = add_seq("CARRY_RIGHT", [
    (40,1),(41,1),(42,1),(41,1),(43,1),(44,1),(45,1),(44,1)
])

PICKUPSTARTFRAME = len(logical)
logical += [
    ("PICKUP_UP",    48, False, "player"),
    ("PICKUP_DOWN",  49, False, "player"),
    ("PICKUP_LEFT",  50, False, "player"),
    ("PICKUP_RIGHT", 50, True,  "player"),
]

THROWSTARTFRAME = len(logical)
logical += [
    ("THROW_UP",    51, False, "player"),
    ("THROW_DOWN",  52, False, "player"),
    ("THROW_LEFT",  53, False, "player"),
    ("THROW_RIGHT", 53, True,  "player"),
]

IDLESTARTFRAME = add_seq("IDLE", [
    (64,0),(65,0),(66,0),(65,0),(66,0),(67,0),(64,0),(67,0),(64,0)
])

DEATHSTARTFRAME = len(logical)
for n, src in enumerate(range(73,77)):
    logical.append((f"DEATH_{n}", src, False, "death"))

BOMBSTARTFRAME = len(logical)
for n, src in enumerate(range(77,80)):
    logical.append((f"BOMB_{n}", src, False, "bomb"))

SHADOWSTARTFRAME = len(logical)
logical.append(("SHADOW", 80, False, "shadow"))

STATICSTARTFRAME = len(logical)
logical.append(("STATIC_DOWN", 72, False, "player"))

FIRSTSPECIALFRAME = len(logical)

# Convert logical frames to global GameSprites tile indices.
frame_entries = []
for name, src, mirror, family in logical:
    if family == "player":
        refs, flips = player_ref(src, mirror)
    elif family == "death":
        local, flips = death_ref(src, mirror)
        refs = [0xFF if t == 0xFF else FIRSTDEATHSPRITE+t for t in local]
    elif family == "bomb":
        local, flips = bomb_frame_refs[src-77]
        refs = [0xFF if t == 0xFF else FIRSTBOMBSPRITE+t for t in local]
    elif family == "shadow":
        refs = [0xFF,0xFF,0xFF,0xFF,SHADOW_SPRITE,SHADOW_SPRITE]
        flips = (0,0,0,0,0,1)
    else:
        raise AssertionError(family)

    if flips not in MIRROR_INDEX:
        raise SystemExit(f"missing mirror pattern for {name}: {flips}")
    frame_entries.append((name, refs, MIRROR_INDEX[flips]))

# Sanity checks against the u8 sprite index and 6-bit palette offset formats.
for map_no in range(14):
    sp = GFX / f"map{map_no}" / "specialsprites.inc"
    text = re.sub(r"/\*.*?\*/", "", sp.read_text(), flags=re.S)
    text = re.sub(r"//.*", "", text)
    vals = [int(x,0) for x in re.findall(r"0x[0-9A-Fa-f]+|\b\d+\b", text)]
    count = len(vals)//64
    if FIRSTSPECIALSPRITE + count > 256:
        raise SystemExit(f"MAP {map_no}: sprite tile index exceeds 255")

# -------- Writers --------
def write_tiles(path, tiles, title):
    # Base sprites are packed 4bpp: two palette indices per byte, high nibble first.
    lines = [f"/* Generated from sprites.png by tools/rebuild_sprites.py: {title}; packed 4bpp */", ""]
    for ti, tile in enumerate(tiles):
        if max(tile, default=0) > 15:
            raise SystemExit(f"tile {ti} in {title} exceeds 4bpp")
        lines.append(f"/* tile {ti} */")
        for y in range(8):
            row = tile[y*8:(y+1)*8]
            packed = [((row[x] & 15) << 4) | (row[x+1] & 15) for x in range(0,8,2)]
            lines.append("  " + ",".join(f"0x{v:02X}" for v in packed) + ",")
        lines.append("")
    path.write_text("\n".join(lines))

write_tiles(GFX / "bomber.inc", pbank.tiles, "shared player tiles")
write_tiles(GFX / "death.inc", dbank.tiles, "death tiles")
write_tiles(GFX / "bomb.inc", bomb_tiles, "bomb tiles; four tiles per frame")

# The falling-block masks are PNG-backed too. block.png is a 16-pixel-wide
# sheet containing three 8x8 tiles, using the same magenta transparency key
# and index-1 dark outline color as sprites.png.
block_img = Image.open(GFX / "block.png").convert("RGB")
if block_img.size != (16, 16):
    raise SystemExit(f"block.png must be 16x16 (three tiles + one empty slot); got {block_img.size}")
block_tiles = []
for ti in range(3):
    tx, ty = (ti & 1) * 8, (ti >> 1) * 8
    tile = []
    for y in range(8):
        for x in range(8):
            px = block_img.getpixel((tx+x, ty+y))
            try:
                idx = PLAYER[px]
            except KeyError:
                raise SystemExit(f"block.png tile {ti}: unexpected color {px}")
            if idx not in (0,1):
                raise SystemExit(f"block.png tile {ti}: only transparent/index-1 pixels are allowed")
            tile.append(idx)
    block_tiles.append(tuple(tile))
write_tiles(GFX / "block.inc", block_tiles, "falling block tiles from block.png")


# MAP15 / CLIFF PUNCH punch + fall art.  This uses the ordinary player
# palette and is appended to GameSprites[] only for MAP15, so the feature costs
# no palette bytes and does not bloat the other 28 child ROMs.
map15_pf = Image.open(GFX / "map15" / "punchfall.png").convert("RGB")
if map15_pf.size != (16,104):
    raise SystemExit(f"map15/punchfall.png must be 16x104; got {map15_pf.size}")
map15_tiles=[]
def map15_add_tile(tx,ty):
    tile=[]
    for y in range(8):
        for x in range(8):
            px=map15_pf.getpixel((tx+x,ty+y))
            try:
                tile.append(PLAYER[px])
            except KeyError:
                raise SystemExit(f"map15/punchfall.png tile {tx//8},{ty//8}: unexpected player-palette color {px}")
    map15_tiles.append(tuple(tile))
# 3 authored 16x24 punch frames (up/down/left), then 16x16 fall frame,
# then the left 8x8 cell of each final 1x1 falling/star frame.
for ty in range(0,72,8):
    map15_add_tile(0,ty); map15_add_tile(8,ty)
for ty in range(72,88,8):
    map15_add_tile(0,ty); map15_add_tile(8,ty)
map15_add_tile(0,88)
map15_add_tile(0,96)
if len(map15_tiles)!=24:
    raise SystemExit(f"MAP15 punch/fall pack expected 24 tiles, got {len(map15_tiles)}")
write_tiles(GFX / "map15" / "packed_specialsprites.inc", map15_tiles,
            "MAP15 punch/fall player-palette tiles from punchfall.png")

(GFX / "spriteoffsets.inc").write_text(f"""/* Generated from sprites.png by tools/rebuild_sprites.py */
#define FIRSTDEATHSPRITE {FIRSTDEATHSPRITE}
#define FIRSTBOMBSPRITE {FIRSTBOMBSPRITE}
#define SHADOW_SPRITE {SHADOW_SPRITE}
#define BLOCK_SPRITE {BLOCK_SPRITE}
#define FIRSTSPECIALSPRITE {FIRSTSPECIALSPRITE}
""")

(GFX / "sprites.inc").write_text(r'''/* Base sprite tiles are packed 4bpp (32 bytes/tile). */
#ifndef MB_RESIDENT_MIDI
const unsigned char GameSprites[] PROGMEM = {
#include "bomber.inc"
#include "death.inc"
#include "bomb.inc"
#include "block.inc"
#if MAP == 15
#include "map15/packed_specialsprites.inc"
#elif MAP == 20 && MYSTERY_CART_GIMMICK
#include "map20/packed_specialsprites.inc"
#endif
};
#endif

/* Only maps with real direct-color sprite art include a flash bank.
   MAP5 and MAP20 portal overlays alias their flash MapTiles[] frames directly.
   Empty maps still expose a zero-length symbol for the assembly blitter, but
   no sprite bytes are linked. */
#if MAP == 4 || MAP == 7
const unsigned char SpecialSprites[] PROGMEM = {
#if MAP == 4
#include "map4/specialsprites.inc"
#else
#include "map7/specialsprites.inc"
#endif
};
#endif
''')

# pallet.inc is generated from palettes.png by tools/rebuild_graphics.py.

# Frame table writer.
# Only MANIC MINECART (MAP4) and MYSTERY CART (MAP20) need the historical
# minecart metasprite frames. Other maps use the compact shared physical table, so collapse
# repeated shared logical poses into a physical table plus a 1-byte map. This
# keeps every logical frame number unchanged while saving ROM in larger stages.
shared_unique=[]
shared_lookup={}
shared_xmirror_lookup={}
shared_frame_map=[]

# FrameMap bit 7 means: draw this physical metasprite horizontally mirrored.
# The sprite tile pack already deduplicates the underlying 8x8 art, but older
# frames.inc still kept a second seven-byte FrameTable record for right-facing
# poses and mirrored animation half-cycles.  Fold those records too: reverse
# each 2-tile row and invert the per-slot horizontal mirror bits at draw time.
def frame_key(refs, mi):
    return (tuple(refs), tuple(MIRROR_PATTERNS[mi]))

def xmirror_frame_key(refs, mi):
    ptn=MIRROR_PATTERNS[mi]
    mrefs=(refs[1],refs[0],refs[3],refs[2],refs[5],refs[4])
    mptn=(1-ptn[1],1-ptn[0],1-ptn[3],1-ptn[2],1-ptn[5],1-ptn[4])
    return (tuple(mrefs), tuple(mptn))

for name,refs,mi in frame_entries:
    key=frame_key(refs,mi)
    if key in shared_lookup:
        shared_frame_map.append(shared_lookup[key])
        continue
    if key in shared_xmirror_lookup:
        shared_frame_map.append(0x80 | shared_xmirror_lookup[key])
        continue
    fi=len(shared_unique)
    shared_lookup[key]=fi
    shared_xmirror_lookup[xmirror_frame_key(refs,mi)]=fi
    shared_unique.append((name,refs,mi))
    shared_frame_map.append(fi)
SHARED_UNIQUE_FRAMES=len(shared_unique)

lines = [
    "/* Generated from sprites.png by tools/rebuild_sprites.py. */",
    "/* Each physical frame is six 8x8 tile slots + one packed six-bit mirror mask. */",
    "/* FrameMap bit 7 horizontally mirrors a physical frame; low 7 bits index it. */",
    "/* 0xFF means that 8x8 slot is empty. */",
    "",
    f"#define WALK_UP_STARTFRAME {WALK_UP_STARTFRAME}",
    f"#define WALK_DOWN_STARTFRAME {WALK_DOWN_STARTFRAME}",
    f"#define WALK_LEFT_STARTFRAME {WALK_LEFT_STARTFRAME}",
    f"#define WALK_RIGHT_STARTFRAME {WALK_RIGHT_STARTFRAME}",
    f"#define STUNNEDSTARTFRAME {STUNNEDSTARTFRAME}",
    f"#define CARRY_UP_STARTFRAME {CARRY_UP_STARTFRAME}",
    f"#define CARRY_DOWN_STARTFRAME {CARRY_DOWN_STARTFRAME}",
    f"#define CARRY_LEFT_STARTFRAME {CARRY_LEFT_STARTFRAME}",
    f"#define CARRY_RIGHT_STARTFRAME {CARRY_RIGHT_STARTFRAME}",
    f"#define PICKUPSTARTFRAME {PICKUPSTARTFRAME}",
    f"#define THROWSTARTFRAME {THROWSTARTFRAME}",
    f"#define IDLESTARTFRAME {IDLESTARTFRAME}",
    f"#define DEATHSTARTFRAME {DEATHSTARTFRAME}",
    f"#define BOMBSTARTFRAME {BOMBSTARTFRAME}",
    f"#define SHADOWSTARTFRAME {SHADOWSTARTFRAME}",
    f"#define STATICSTARTFRAME {STATICSTARTFRAME}",
    f"#define FIRSTSPECIALFRAME {FIRSTSPECIALFRAME}",
    f"#define SHARED_UNIQUE_FRAMES {SHARED_UNIQUE_FRAMES}",
    "",
    "#define PICKUP_UP_FRAME    (PICKUPSTARTFRAME+0)",
    "#define PICKUP_DOWN_FRAME  (PICKUPSTARTFRAME+1)",
    "#define PICKUP_LEFT_FRAME  (PICKUPSTARTFRAME+2)",
    "#define PICKUP_RIGHT_FRAME (PICKUPSTARTFRAME+3)",
    "#define THROW_UP_FRAME     (THROWSTARTFRAME+0)",
    "#define THROW_DOWN_FRAME   (THROWSTARTFRAME+1)",
    "#define THROW_LEFT_FRAME   (THROWSTARTFRAME+2)",
    "#define THROW_RIGHT_FRAME  (THROWSTARTFRAME+3)",
    "",
]

def vfmt(v):
    return "0xFF" if v == 0xFF else str(v)

def append_frame(lines, fi, name, refs, mi):
    lines.append(f"  /* frame {fi}: {name} */")
    lines.append(f"  {vfmt(refs[0])},{vfmt(refs[1])},")
    lines.append(f"  {vfmt(refs[2])},{vfmt(refs[3])},")
    lines.append(f"  {vfmt(refs[4])},{vfmt(refs[5])},")
    mask=sum((bit&1)<<n for n,bit in enumerate(MIRROR_PATTERNS[mi]))
    lines.append(f"  0x{mask:02X},")
    lines.append("")

lines += [
    "/* Every map uses the compact shared physical frame table.  Logical frame",
    "   numbers remain stable through FrameMap; MAP4/20 append three physical minecart",
    "   records for four logical orientations after the shared physical records. */",
    "const unsigned char FrameMap[] PROGMEM = {",
]
for i in range(0,len(shared_frame_map),20):
    lines.append("  "+",".join(str(v) for v in shared_frame_map[i:i+20]) + ",")
lines += [
    "#if MAP == 4 || (MAP == 20 && MYSTERY_CART_GIMMICK)",
    "  SHARED_UNIQUE_FRAMES+0,SHARED_UNIQUE_FRAMES+1,SHARED_UNIQUE_FRAMES+2,0x80|(SHARED_UNIQUE_FRAMES+2),",
    "#endif",
    "};",
    "const unsigned char FrameTable[] PROGMEM = {",
]
for fi,(name,refs,mi) in enumerate(shared_unique):
    append_frame(lines,fi,name,refs,mi)
lines += [
    "#if MAP == 4",
    '#include "map4/specialframes.inc"',
    "#elif MAP == 20 && MYSTERY_CART_GIMMICK",
    '#include "map20/specialframes.inc"',
    "#endif",
    "};",
    "",
    "const char FireSequence[] PROGMEM = {0,1,2,1,0,0,};",
    "",
    "",
    "#define NUMIDLEFRAMES 9",
    "",
]
(GFX / "frames.inc").write_text("\n".join(lines))

# Human-readable manifest.
manifest = f"""MegaBomber shared sprite layout
===============================
Source: data/graphics/sprites.png (128x264, transparency key RGB 218,0,218)

Logical frame ranges
  normal walk up      {WALK_UP_STARTFRAME:3d}-{WALK_UP_STARTFRAME+7:3d}: 0,1,2,1,0,1M,2M,1M
  normal walk down    {WALK_DOWN_STARTFRAME:3d}-{WALK_DOWN_STARTFRAME+7:3d}: 0,1,2,1,0,1M,2M,1M
  normal walk left    {WALK_LEFT_STARTFRAME:3d}-{WALK_LEFT_STARTFRAME+7:3d}: authored 0,1,2,1,0,3,4,3
  normal walk right   {WALK_RIGHT_STARTFRAME:3d}-{WALK_RIGHT_STARTFRAME+7:3d}: X-mirror of left
  stunned/dizzy       {STUNNEDSTARTFRAME:3d}-{STUNNEDSTARTFRAME+7:3d}: 0,1,2,1,0,1M,2M,1M
  carry walk up       {CARRY_UP_STARTFRAME:3d}-{CARRY_UP_STARTFRAME+7:3d}: 0,1,2,1,0,1M,2M,1M
  carry walk down     {CARRY_DOWN_STARTFRAME:3d}-{CARRY_DOWN_STARTFRAME+7:3d}: 0,1,2,1,0,1M,2M,1M
  carry walk left     {CARRY_LEFT_STARTFRAME:3d}-{CARRY_LEFT_STARTFRAME+7:3d}: 0,1,2,1,3,4,5,4
  carry walk right    {CARRY_RIGHT_STARTFRAME:3d}-{CARRY_RIGHT_STARTFRAME+7:3d}: X-mirror of left
  pickup              {PICKUPSTARTFRAME:3d}-{PICKUPSTARTFRAME+3:3d}: up,down,left,right(mirror)
  throw/jump          {THROWSTARTFRAME:3d}-{THROWSTARTFRAME+3:3d}: up,down,left,right(mirror)
  idle                {IDLESTARTFRAME:3d}-{IDLESTARTFRAME+8:3d}: 0,1,2,1,2,3,0,3,0
  death               {DEATHSTARTFRAME:3d}-{DEATHSTARTFRAME+3:3d}
  bomb                {BOMBSTARTFRAME:3d}-{BOMBSTARTFRAME+2:3d}
  shadow              {SHADOWSTARTFRAME:3d}
  static down         {STATICSTARTFRAME:3d}
  first level special {FIRSTSPECIALFRAME:3d}

Sprite tile ranges
  player/shared       0-{FIRSTDEATHSPRITE-1} ({FIRSTDEATHSPRITE} tiles, packed 4bpp; includes SHADOW_SPRITE={SHADOW_SPRITE})
  death               {FIRSTDEATHSPRITE}-{FIRSTBOMBSPRITE-1} ({len(dbank.tiles)} tiles, packed 4bpp)
  bomb                {FIRSTBOMBSPRITE}-{BLOCK_SPRITE-1} ({len(bomb_tiles)} tiles, packed 4bpp)
  falling block       {BLOCK_SPRITE}-{BLOCK_SPRITE+2} (3 packed 4bpp tiles)
  first level special {FIRSTSPECIALSPRITE} (MAP15 packed 4bpp punch/fall; other legacy specials direct 8bpp)

Palette
  Bomberman uses 9 visible indexed colors + index 0 transparent.
  Bombs use 11 visible indexed colors + index 0 transparent.
  The old embedded literal 0x87 player pixel and 0x0E bomb pixels are now proper palette entries.
"""
(GFX / "sprite_layout.txt").write_text(manifest)

print(manifest)
