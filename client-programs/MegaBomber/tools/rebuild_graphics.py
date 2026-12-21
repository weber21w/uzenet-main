#!/usr/bin/env python3
"""Regenerate every non-sprite pixel-data .inc from editable PNG sources.

The source PNGs use the exact Uzebox BBGGGRRR palette where palette index N is
also the byte written to the AVR tile data.  sprites.png/block.png are handled
by rebuild_sprites.py because those use the packed palette-index sprite format.
"""
from pathlib import Path
from PIL import Image
import json, math

ROOT = Path(__file__).resolve().parents[1]
GFX = ROOT / "data" / "graphics"
MANIFEST = json.loads((GFX / "graphics_manifest.json").read_text())


def uzebox_rgb(v):
    r = v & 7
    g = (v >> 3) & 7
    b = (v >> 6) & 3
    return (round(r * 255 / 7), round(g * 255 / 7), round(b * 255 / 3))

EXACT_RGB_TO_BYTE = {uzebox_rgb(v): v for v in range(256)}
EXACT_PALETTE = [c for v in range(256) for c in uzebox_rgb(v)]


def read_indices(path, transparent_byte=0xFE):
    im = Image.open(path)
    if im.mode == "P" and (im.getpalette() or [])[:768] == EXACT_PALETTE:
        return im.width, im.height, list(im.getdata())
    rgba = im.convert("RGBA")
    out = []
    for p in rgba.getdata():
        if p[3] == 0:
            out.append(transparent_byte)
            continue
        rgb = p[:3]
        if rgb not in EXACT_RGB_TO_BYTE:
            raise SystemExit(f"{path}: color {rgb} is not an exact Uzebox BBGGGRRR color")
        out.append(EXACT_RGB_TO_BYTE[rgb])
    return rgba.width, rgba.height, out


def read_tiles(path, count, transparent_byte=0xFE):
    w, h, data = read_indices(path, transparent_byte)
    if w != 16 or h % 8:
        raise SystemExit(f"{path}: expected a 16-pixel-wide, 8-pixel-aligned tile sheet; got {w}x{h}")
    if (h // 8) * 2 < count:
        raise SystemExit(f"{path}: needs {count} tiles, contains only {(h//8)*2} slots")
    tiles = []
    for ti in range(count):
        tx = (ti & 1) * 8
        ty = (ti >> 1) * 8
        tile = []
        for y in range(8):
            start = (ty + y) * w + tx
            tile.extend(data[start:start+8])
        tiles.append(tile)
    return tiles


def read_grid_tiles(path, transparent_byte=0xFE):
    """Read an arbitrary 8x8-aligned image in row-major tile order."""
    w, h, data = read_indices(path, transparent_byte)
    if w % 8 or h % 8:
        raise SystemExit(f"{path}: dimensions must be multiples of 8; got {w}x{h}")
    tiles = []
    for ty in range(0, h, 8):
        for tx in range(0, w, 8):
            tile = []
            for y in range(8):
                start = (ty + y) * w + tx
                tile.extend(data[start:start+8])
            tiles.append(tile)
    return w // 8, h // 8, tiles


def dedupe_tiles(tiles):
    """Return first-seen unique tiles and a source-slot -> unique index map."""
    unique = []
    lookup = {}
    tilemap = []
    for tile in tiles:
        key = bytes(tile)
        idx = lookup.get(key)
        if idx is None:
            idx = len(unique)
            lookup[key] = idx
            unique.append(tile)
        tilemap.append(idx)
    return unique, tilemap


def direct_fragment(tiles, first_comment=0):
    lines = []
    for i, tile in enumerate(tiles):
        lines.append(f"/* tile {i + first_comment} */")
        lines.append("")
        for y in range(8):
            row = tile[y*8:(y+1)*8]
            lines.append("  " + ",".join(f"0x{v:02X}" for v in row) + ",")
        lines.append("")
    return "\n".join(lines)


def bitmap_rows(tiles):
    out = []
    for tile in tiles:
        for y in range(8):
            b = 0
            for x in range(8):
                if tile[y*8+x] != 0:
                    b |= 1 << (7-x)
            out.append(b)
    return out

# Shared powerups: raw fragment included inside every map's MapTiles[] array.
powerups = read_tiles(GFX / "powerups.png", MANIFEST["powerups"])[:20]  # five 16x16 metatiles; poison removed
(GFX / "powerups.inc").write_text("/* Generated from powerups.png by tools/rebuild_graphics.py; poison removed */\n" + direct_fragment(powerups))

# Compact 1bpp RAM font.
font_tiles = read_tiles(GFX / "font.png", MANIFEST["font_tiles"])
font_rows = bitmap_rows(font_tiles)
lines = ["/* Generated from font.png by tools/rebuild_graphics.py */", "const char FontTiles[] PROGMEM = {"]
for i in range(MANIFEST["font_tiles"]):
    lines.append(f"  /* tile {i} */")
    lines += [f"  0b{v:08b}," for v in font_rows[i*8:(i+1)*8]]
    lines.append("")
lines.append("};\n")
(GFX / "font.inc").write_text("\n".join(lines))

# GUI ROM tile table. Result-screen WINNER/DRAW glyphs are generated from the
# compact FontTiles[] into ram_tiles[] together with the SPI-backed portraits
# and trophies, so only the 13 ordinary GUI/frame tiles remain in AVR flash.
gui = MANIFEST["gui"]
gbase = read_tiles(GFX / "gui" / "guitiles.png", gui["base_tiles"])
lines = [
    "/* Generated from guitiles.png by tools/rebuild_graphics.py */",
    "const char GuiTiles[] PROGMEM = {", direct_fragment(gbase),
    "};", "const char GuiMap[] PROGMEM=", "{", "};", ""
]
(GFX / "gui" / "guitiles.inc").write_text("\n".join(lines))

# Sand Man is a large 48x48 background object with two animation frames
# stacked vertically in sandman.png.  Store only first-seen unique 8x8 tiles
# across BOTH frames, then draw the object through a compact 6x6 tile map.
# This is intentionally separate from the standard gameplay tile sequence:
# those IDs are arithmetic/semantic and should not be globally deduplicated.
sand_dir = GFX / "map5"
sw, sh, sand_slots = read_grid_tiles(sand_dir / "sandman.png")
if (sw, sh) != (6, 12):
    raise SystemExit(f"{sand_dir/'sandman.png'}: expected 48x96 (6x12 tiles), got {sw*8}x{sh*8}")
sand_unique, sand_map = dedupe_tiles(sand_slots)
if len(sand_unique) > 255:
    raise SystemExit("Sand Man unique-tile map exceeds u8 indexing")
(sand_dir / "sandman_tiles.inc").write_text(
    "/* Generated from sandman.png by tools/rebuild_graphics.py.\n"
    " * Deduplicated across both 6x6 frames; include this fragment inside MapTiles[]. */\n"
    + direct_fragment(sand_unique)
)
(sand_dir / "sandman_defs.inc").write_text("\n".join([
    "/* Generated from sandman.png by tools/rebuild_graphics.py. */",
    "#define SANDMAN_W 6",
    "#define SANDMAN_H 6",
    "#define SANDMAN_FRAMES 2",
    f"#define SANDMAN_UNIQUE_TILES {len(sand_unique)}",
    "",
]))
# The warning frame differs from normal only at tile slots 25..28 (the eyes).
# Store one 36-byte base map plus four alternate eye IDs instead of two full
# 36-byte maps. Full-frame warning draws paint the normal frame first, then the
# four alternate eye tiles.
if [i for i in range(36) if sand_slots[i] != sand_slots[36+i]] != [25,26,27,28]:
    raise SystemExit("Sand Man warning frame must differ only at eye slots 25..28")
mlines = [
    "/* Generated from sandman.png by tools/rebuild_graphics.py. */",
    "const unsigned char SandManMap[SANDMAN_W*SANDMAN_H] PROGMEM = {",
]
for y in range(6):
    row = sand_map[y*6:(y+1)*6]
    mlines.append("  " + ",".join(str(v) for v in row) + ",")
mlines += [
    "};",
    "const unsigned char SandManEyes[4] PROGMEM = {" + ",".join(str(sand_map[36+i]) for i in range(25,29)) + "};",
    "",
]
(sand_dir / "sandman_map.inc").write_text("\n".join(mlines))

# MAP5's three authored 16x16 portal frames remain ordinary flash tiles
# (source slots 140..151).  Keeping them in MapTiles[] avoids reserving four
# ram_tiles and removes the runtime quadrant reconstruction path.
portal_inc = sand_dir / "portal_quadrants.inc"
if portal_inc.exists():
    portal_inc.unlink()

# SEESAW is a 48x16 object with two vertical animation frames in seesaw.png.
# As with Sand Man, keep the standard gameplay tile IDs positional and append
# only the deduplicated gimmick bank after the normal map tiles.
seesaw_dir = GFX / "map6"
vw, vh, seesaw_slots = read_grid_tiles(seesaw_dir / "seesaw.png")
if (vw, vh) != (6, 4):
    raise SystemExit(f"{seesaw_dir/'seesaw.png'}: expected 48x32 (6x4 tiles), got {vw*8}x{vh*8}")
seesaw_unique, seesaw_map = dedupe_tiles(seesaw_slots)
if len(seesaw_unique) > 255:
    raise SystemExit("SeeSaw unique-tile map exceeds u8 indexing")
(seesaw_dir / "seesaw_tiles.inc").write_text(
    "/* Generated from seesaw.png by tools/rebuild_graphics.py.\n"
    " * Deduplicated across both 6x2 frames; include inside MapTiles[]. */\n"
    + direct_fragment(seesaw_unique)
)
(seesaw_dir / "seesaw_defs.inc").write_text("\n".join([
    "/* Generated from seesaw.png by tools/rebuild_graphics.py. */",
    "#define SEESAW_W 6",
    "#define SEESAW_H 2",
    "#define SEESAW_FRAMES 2",
    f"#define SEESAW_UNIQUE_TILES {len(seesaw_unique)}",
    "",
]))
vlines = [
    "/* Generated from seesaw.png by tools/rebuild_graphics.py. */",
    "const unsigned char SeeSawMap[SEESAW_FRAMES][SEESAW_W*SEESAW_H] PROGMEM = {",
]
for frame in range(2):
    vlines.append("  {")
    base = frame * 12
    for y in range(2):
        row = seesaw_map[base + y*6:base + (y+1)*6]
        vlines.append("    " + ",".join(str(v) for v in row) + ",")
    vlines.append("  },")
vlines += ["};", ""]
(seesaw_dir / "seesaw_map.inc").write_text("\n".join(vlines))


# MAP10 / CLANK CLANK has its own 48x32 seesaw artwork extracted from the
# supplied level strip. Generate it independently from MAP6.
seesaw9_dir = GFX / "map10"
v9w, v9h, seesaw9_slots = read_grid_tiles(seesaw9_dir / "seesaw.png")
if (v9w, v9h) != (6, 4):
    raise SystemExit(f"{seesaw9_dir/'seesaw.png'}: expected 48x32 (6x4 tiles), got {v9w*8}x{v9h*8}")
seesaw9_unique, seesaw9_map = dedupe_tiles(seesaw9_slots)
if len(seesaw9_unique) > 255:
    raise SystemExit("CLANK CLANK SeeSaw unique-tile map exceeds u8 indexing")
(seesaw9_dir / "seesaw_tiles.inc").write_text(
    "/* Generated from map10/seesaw.png by tools/rebuild_graphics.py.\n"
    " * Deduplicated across both 6x2 frames; include inside MapTiles[]. */\n"
    + direct_fragment(seesaw9_unique)
)
(seesaw9_dir / "seesaw_defs.inc").write_text("\n".join([
    "/* Generated from map10/seesaw.png by tools/rebuild_graphics.py. */",
    "#define SEESAW_W 6",
    "#define SEESAW_H 2",
    "#define SEESAW_FRAMES 2",
    f"#define SEESAW_UNIQUE_TILES {len(seesaw9_unique)}",
    "",
]))
v9lines = [
    "/* Generated from map10/seesaw.png by tools/rebuild_graphics.py. */",
    "const unsigned char SeeSawMap[SEESAW_FRAMES][SEESAW_W*SEESAW_H] PROGMEM = {",
]
for frame in range(2):
    v9lines.append("  {")
    base = frame * 12
    for y in range(2):
        row = seesaw9_map[base + y*6:base + (y+1)*6]
        v9lines.append("    " + ",".join(str(v) for v in row) + ",")
    v9lines.append("  },")
v9lines += ["};", ""]
(seesaw9_dir / "seesaw_map.inc").write_text("\n".join(v9lines))


# RING OF FIRE custom corner flame source slots remain after the canonical
# compiled oil-ring bank in map11/leveltiles.png, but are deliberately not
# compiled: runtime corners use shared FIRE_CENTER so all 36 RAM tiles remain
# available for sprite compositing.

# MAP3 / NINJA HOUSE: canonical gameplay bank with SIX block-dissolve frames
# (143 tiles incl. the timer glyphs at 132..142), then the trampoline (143..146),
# one unused black alignment tile (147) and a 2-frame trapdoor (148..155).

# MAP15 / CLIFF PUNCH is driven by the supplied 16x656 source strip.
# Slots 0..138 are the canonical gameplay sequence, slot 139 is the source
# alignment cell, and slots 140..163 are six authored 16x16 cliff metatiles.
# Append four black 8x8 tiles for the solid top-center hole metatile.
grass_dir = GFX / "map15"
gw, gh, grass_data = read_indices(grass_dir / "grass_source.png")
if (gw, gh) != (16, 656):
    raise SystemExit(f"{grass_dir/'grass_source.png'}: expected 16x656, got {gw}x{gh}")
# Preserve the exact BBGGGRRR source pixels and add four all-black tile slots.
grass_img = Image.open(grass_dir / "grass_source.png").convert("RGBA")
grass_level = Image.new("RGBA", (16, 672), (0,0,0,255))
grass_level.paste(grass_img, (0,0))
grass_level.save(grass_dir / "leveltiles.png")

# Per-map graphics.
for sm, cfg in MANIFEST["maps"].items():
    m = int(sm)
    d = GFX / f"map{m}"
    if m == 2:
        # MAP2 / IGLOO ARENA keeps its canonical 44-tile special bank, but the
        # 36 igloo visual slots are sourced explicitly from igloo_bg.png.  The
        # full 48x48 foreground.png uses the same pink key as SOUTH POLE; only
        # the ten authored foreground fragments are compiled as 1bpp masks.
        raw = read_tiles(d / "leveltiles.png", cfg["base_tiles"] + cfg["special_tiles"])
        base = raw[:cfg["base_tiles"]]
        special = raw[cfg["base_tiles"]:]
        iw, ih, igtiles = read_grid_tiles(d / "igloo_bg.png")
        if (iw, ih) != (6, 6):
            raise SystemExit(f"{d/'igloo_bg.png'}: expected 48x48, got {iw*8}x{ih*8}")
        ig_rel = [0,1,16,17,3,4, 2,14,24,25,15,5, 34,18,26,27,20,35,
                  19,30,28,29,31,21, 6,7,22,23,10,11, 8,9,32,33,12,13]
        for n, rel in enumerate(ig_rel):
            special[8 + rel] = igtiles[n]
        ss = []

        # PASS367: the IGLOO foreground is the whole shell, authored as
        # igloo_fg.png (48x48 RGBA, same layout as igloo_bg.png).  Any pixel
        # with alpha>0 is foreground and must equal igloo_bg.png; transparent
        # pixels let sprites show.  Masks are deduplicated and addressed by
        # IglooFgMaskIndex[rel] (rel = special slot - 8, 255 = no foreground).
        fgi = Image.open(d / "igloo_fg.png").convert("RGBA")
        bgi = Image.open(d / "igloo_bg.png").convert("RGB")
        if fgi.size != (48,48):
            raise SystemExit(f"{d/'igloo_fg.png'}: expected 48x48, got {fgi.size}")
        fgtiles = []
        uniq = {}
        igloo_fg_index = [255]*36
        for n, rel in enumerate(ig_rel):
            tx, ty = n % 6, n // 6
            t = []
            for y in range(8):
                for x in range(8):
                    px = fgi.getpixel((tx*8+x,ty*8+y))
                    if px[3] == 0:
                        t.append(0)
                    else:
                        if px[:3] != bgi.getpixel((tx*8+x,ty*8+y)):
                            raise SystemExit('MAP2 igloo_fg.png opaque pixel differs from igloo_bg.png')
                        t.append(1)
            if any(t):
                key = tuple(t)
                if key not in uniq:
                    uniq[key] = len(fgtiles)
                    fgtiles.append(t)
                igloo_fg_index[rel] = uniq[key]
        if len(fgtiles) != cfg["foreground_masks"]:
            raise SystemExit(f'MAP2 foreground mask count mismatch: {len(fgtiles)} unique masks, manifest says {cfg["foreground_masks"]}')
    elif m == 9:
        # MAP9 / HIDE SEEK BOOM keeps the shared 0..138 gameplay sequence, then
        # repacks six authored 16x16 gimmick metatiles from source slots 140..163.
        # Source slot 139 is an unused legacy glyph fragment and is ignored.
        raw = read_tiles(d / "leveltiles.png", 164)
        base = raw[:139]
        special = raw[140:144] + raw[160:164] + raw[144:160]
        # HIDE SEEK BOOM foliage is an aligned post-sprite foreground mask, not
        # a sprite bank.  Keeping special_sprites at zero prevents vegetation
        # from consuming sprite slots or colliding with ordinary bomber frames.
        ss = []
        if cfg["foreground_masks"]:
            fgi = Image.open(d / "foreground.png").convert("RGB")
            if fgi.size != (16,16):
                raise SystemExit(f"{d/'foreground.png'}: expected 16x16, got {fgi.size}")
            fgtiles=[]
            for ty in range(2):
                for tx in range(2):
                    t=[]
                    for y in range(8):
                        for x in range(8):
                            px=fgi.getpixel((tx*8+x, ty*8+y))
                            t.append(0 if px==(228,0,255) else 1)
                    fgtiles.append(t)
            if len(fgtiles) != cfg["foreground_masks"]:
                raise SystemExit('MAP9 foreground mask count mismatch')
        else:
            fgtiles=[]
    elif m in (5, 7):
        # MAP5 and MAP7 retain their authored gimmick tails after one unused
        # alignment slot. MAP5 compiles all three 2x2 portal frames directly
        # into flash; MAP7 compiles all three 2x2 trapdoor frames.
        raw = read_tiles(d / "leveltiles.png", 152)
        base = raw[:139]
        special = raw[140:140 + cfg["special_tiles"]]
        ss = read_tiles(d / "specialsprites.png", cfg["special_sprites"], transparent_byte=0xFE) if cfg["special_sprites"] else [] if cfg["special_sprites"] else []
        fgtiles = read_tiles(d / "foreground.png", cfg["foreground_masks"], transparent_byte=0x00) if cfg["foreground_masks"] else [] if cfg["foreground_masks"] else []
    elif m == 3:
        raw = read_tiles(d / "leveltiles.png", cfg["base_tiles"] + 13)
        base = raw[:cfg["base_tiles"]]
        special = raw[143:147] + raw[148:156]
        if len(special) != cfg["special_tiles"]:
            raise SystemExit('MAP3 special tile count mismatch')
        ss = []
        fgtiles = []
    elif m == 15:
        # CLIFF PUNCH: canonical gameplay slots 0..138 come directly from
        # grass_source.png. Skip alignment slot 139; compile the six authored
        # cliff metatiles (140..163) plus the four generated black hole tiles.
        raw = read_tiles(d / "leveltiles.png", 168)
        base = raw[:139]
        special = raw[140:164] + raw[164:168]
        ss = read_tiles(d / "specialsprites.png", cfg["special_sprites"], transparent_byte=0xFE) if cfg["special_sprites"] else [] if cfg["special_sprites"] else []
        fgtiles = read_tiles(d / "foreground.png", cfg["foreground_masks"], transparent_byte=0x00) if cfg["foreground_masks"] else [] if cfg["foreground_masks"] else []
    elif m == 4:
        # MANIC MINECART's compacted strip has the 139-tile gameplay bank plus
        # 24 authored special 8x8 tiles (V/H + three corners + cart). The
        # dual-track layout requires the missing top-left corner, stored
        # separately as an editable 16x16 PNG.
        level = read_tiles(d / "leveltiles.png", cfg["base_tiles"] + 24)
        base = level[:cfg["base_tiles"]]
        special = level[cfg["base_tiles"]:] + read_tiles(d / "minecart_corner_tl.png", 4)
        ss = read_tiles(d / "specialsprites.png", cfg["special_sprites"], transparent_byte=0xFE) if cfg["special_sprites"] else []
        # MANIC MINECART has no foreground layer.  Older source bundles carried
        # a leftover foreground.png/mask bank which was never included by the
        # map or referenced by the renderer.
        fgtiles = []
    else:
        level = read_tiles(d / "leveltiles.png", cfg["base_tiles"] + cfg["special_tiles"])
        base = level[:cfg["base_tiles"]]
        special = level[cfg["base_tiles"]:]
        ss = read_tiles(d / "specialsprites.png", cfg["special_sprites"], transparent_byte=0xFE) if cfg["special_sprites"] else [] if cfg["special_sprites"] else []
        fgtiles = read_tiles(d / "foreground.png", cfg["foreground_masks"], transparent_byte=0x00) if cfg["foreground_masks"] else [] if cfg["foreground_masks"] else []

    black_tile = [[0x00]*64]
    if m == 4:
        # MANIC MINECART retains two authored 16x16 hard-wall frames.
        # LevelSpecial() changes exactly one known odd/odd hardblock per frame,
        # toggling only that cell's decorative frame.
        lines = ["/* Generated from leveltiles.png by tools/rebuild_graphics.py */", "const char MapTiles[] PROGMEM ={", direct_fragment(base), '#include "../powerups.inc"', '#include "specialtiles.inc"', "/* Shared all-black status-row tile. */", direct_fragment(black_tile), "", "};", ""]
    elif m == 5:
        # Keep the standard gameplay sequence positional: fire/bomb/digit code
        # relies on contiguous arithmetic IDs. The three portal frames are the
        # 12 ordinary special tiles; Sand Man follows the shared black tile.
        lines = ["/* Generated from leveltiles.png + sandman.png by tools/rebuild_graphics.py */", "const char MapTiles[] PROGMEM ={", direct_fragment(base), '#include "../powerups.inc"', '#include "specialtiles.inc"', "/* Shared all-black status-row tile. */", direct_fragment(black_tile), "/* Deduplicated Sand Man overlay tiles. */", '#include "sandman_tiles.inc"', "", "};", ""]
    elif m in (6,10):
        lines = ["/* Generated from leveltiles.png + seesaw.png by tools/rebuild_graphics.py */", "const char MapTiles[] PROGMEM ={", direct_fragment(base), '#include "../powerups.inc"', '#include "specialtiles.inc"', "/* Shared all-black status-row tile. */", direct_fragment(black_tile), "/* Deduplicated SeeSaw gimmick tiles. */", '#include "seesaw_tiles.inc"', "", "};", ""]
    elif m == 9:
        lines = ["/* Generated from leveltiles.png by tools/rebuild_graphics.py */", "const char MapTiles[] PROGMEM ={", direct_fragment(base), '#include "../powerups.inc"', '#include "specialtiles.inc"', "/* Shared all-black status-row tile. */", direct_fragment(black_tile), "", "};", ""]
    else:
        lines = ["/* Generated from leveltiles.png by tools/rebuild_graphics.py */", "const char MapTiles[] PROGMEM ={", direct_fragment(base), '#include "../powerups.inc"', '#include "specialtiles.inc"', "/* Shared all-black status-row tile. */", direct_fragment(black_tile), "", "};", ""]
    (d / "tiles.inc").write_text("\n".join(lines))

    header = ["/* Generated from leveltiles.png by tools/rebuild_graphics.py */"] + ["///////////////////////////////////////////////////"]*4 + ["/////////////////SPECIALS//////////////////////////"] + ["///////////////////////////////////////////////////"]*4 + [""]
    (d / "specialtiles.inc").write_text("\n".join(header) + direct_fragment(special))


    (d / "specialsprites.inc").write_text(f"/* Generated from specialsprites.png by tools/rebuild_graphics.py; 0xFE is transparent. */\n" + direct_fragment(ss))

    if cfg["foreground_masks"]:
        rows = bitmap_rows(fgtiles)
        flines = ["/* Generated from foreground.png by tools/rebuild_graphics.py */", "const char ForegroundMask[] PROGMEM =", "{"]
        for i in range(cfg["foreground_masks"]):
            flines.append(f"  /* mask {i} */")
            flines += [f"  0b{v:08b}," for v in rows[i*8:(i+1)*8]]
            flines.append("")
        flines += ["};", ""]
        if m == 2:
            flines[0] = "/* Generated from igloo_fg.png by tools/rebuild_graphics.py */"
            flines += ["/* Mask number per igloo special slot (slot-8); 255 = no foreground. */",
                       "const unsigned char IglooFgMaskIndex[36] PROGMEM =", "{",
                       "  " + ",".join(str(v) for v in igloo_fg_index), "};", ""]
        (d / "foreground.inc").write_text("\n".join(flines))
    else:
        (d / "foreground.inc").write_text(f"/* MAP{m} has no foreground mask bank. */\n")

# Shared sprite recolor palettes are also PNG-backed.
pw, ph, pdata = read_indices(GFX / "palettes.png")
if (pw, ph) != (16, 6):
    raise SystemExit("palettes.png must be 16x6")
def prow(y,n): return pdata[y*pw:y*pw+n]
white, black, green, red = (prow(i,9) for i in range(4))
death = prow(4,6)
bomb = prow(5,11)
def emit(vals): return "\n".join(f"0x{v:02X}," for v in vals)
(GFX / "pallet.inc").write_text(f"""/* Generated from palettes.png by tools/rebuild_graphics.py */
const char pallet[] PROGMEM= {{
0xFE,//DUMMY

#define BOMBER_PALLET_ENTRIES 9

#define SHADOW_PALLET 0
#define BLOCK_PALLET 3

#define WHITE_PALLET 1
{emit(white)}

#define BLACK_PALLET WHITE_PALLET+BOMBER_PALLET_ENTRIES
{emit(black)}

#define GREEN_PALLET BLACK_PALLET+BOMBER_PALLET_ENTRIES
{emit(green)}

#define RED_PALLET GREEN_PALLET+BOMBER_PALLET_ENTRIES
{emit(red)}

#define DEATH_PALLET (4*BOMBER_PALLET_ENTRIES)
{emit(death)}

#define BOMB_PALLET (DEATH_PALLET+6)
{emit(bomb)}

#if MAP == 20 && MYSTERY_CART_GIMMICK
#include "map20/specialpalette.inc"
#endif

}};
""")

print(f"Rebuilt PNG-backed non-sprite graphics for MAP 0-15; MAP3 NINJA HOUSE is foreground-free; Sand Man: {len(sand_unique)}/{len(sand_slots)} tiles; SeeSaw6: {len(seesaw_unique)}/{len(seesaw_slots)} tiles; SeeSaw10: {len(seesaw9_unique)}/{len(seesaw9_slots)} tiles")
