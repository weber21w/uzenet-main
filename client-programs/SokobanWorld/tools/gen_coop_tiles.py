#!/usr/bin/env python3
"""Generate 17 bespoke 8x8 Co-op tiles (indices 209..225) for Sokoban World.

Uzebox 8-bit BBGGGRRR palette (R=bits 0..2, G=bits 3..5, B=bits 6..7).
Tile map (17 tiles total -> GameTiles[209..225], max VRAM = 30+225 = 255):
  209      : COOP_TILE_SWITCH_UP   (tiled 2x2 -> 4-stud raised amber pressure plate)
  210      : COOP_TILE_SWITCH_DN   (tiled 2x2 -> 4-stud glowing green active plate)
  211, 212 : COOP_TILE_GATE_CLOSED (tiled [211,211 / 212,212] -> iron portcullis)
  213      : COOP_TILE_GATE_OPEN   (tiled 2x2 -> recessed steel grate w/ green LEDs)
  214..217 : COOP_TILE_HEAVY       (16x16 riveted iron vault crate with gold '2P')
  218..221 : COOP_TILE_P1          (16x16 vivid crimson crate with white 'P1')
  222..225 : COOP_TILE_P2          (16x16 vivid cyan-blue crate with white 'P2')
"""
from pathlib import Path
import argparse

def c332(r, g, b):
    return ((b & 3) << 6) | ((g & 7) << 3) | (r & 7)

PAL = {
    '.': c332(0, 0, 0),  # black
    'k': c332(1, 1, 0),  # deep charcoal
    'd': c332(2, 2, 1),  # neutral gunmetal steel
    's': c332(4, 4, 2),  # steel gray
    'l': c332(6, 6, 2),  # bright silver
    'w': c332(7, 7, 3),  # pure white

    # Gold / amber (Switch UP + Heavy '2P' emblem + hazard)
    'o': c332(5, 2, 0),  # dark orange
    'a': c332(7, 4, 0),  # bright orange/amber
    'y': c332(7, 7, 0),  # bright yellow-gold

    # Green (Switch DOWN + Gate OPEN LED)
    'g': c332(0, 3, 0),  # dark green
    'G': c332(1, 6, 0),  # bright green
    'L': c332(4, 7, 1),  # glowing lime

    # Red (P1 crate + Gate CLOSED lock)
    'r': c332(3, 0, 0),  # deep crimson
    'R': c332(6, 0, 0),  # vivid red
    'p': c332(7, 2, 1),  # bright coral highlight

    # Blue / Cyan (P2 crate)
    'b': c332(0, 1, 2),  # deep navy
    'B': c332(0, 3, 3),  # bright royal azure
    'c': c332(2, 6, 3),  # bright cyan highlight
}

def parse_grid(rows, w, h):
    assert len(rows) == h, f"expected {h} rows, got {len(rows)}"
    out = []
    for r in rows:
        assert len(r) == w, f"expected row width {w}, got {len(r)}: {r!r}"
        out.append([PAL[ch] for ch in r])
    return out

def split_16x16(grid16):
    """Split a 16x16 pixel grid into 4 row-major 8x8 tiles: TL, TR, BL, BR."""
    tiles = []
    for ty in (0, 8):
        for tx in (0, 8):
            t = []
            for y in range(8):
                t.extend(grid16[ty + y][tx : tx + 8])
            tiles.append(t)
    return tiles

def flat_8x8(grid8):
    t = []
    for y in range(8):
        t.extend(grid8[y])
    return t

def build_coop_tiles():
    # 209: SWITCH_UP (8x8 tiled 2x2 -> industrial 4-pad raised orange/gold switch)
    switch_up = flat_8x8(parse_grid([
        "kkkkkkkk",
        "kddddddk",
        "kdyyyyok",
        "kdyyaaok",
        "kdaaaaok",
        "kdoooook",
        "kddddddk",
        "kkkkkkkk",
    ], 8, 8))

    # 210: SWITCH_DN (8x8 tiled 2x2 -> depressed glowing green switch)
    switch_dn = flat_8x8(parse_grid([
        "........",
        ".kkkkkk.",
        ".kgGGgk.",
        ".kGLLGk.",
        ".kGLLGk.",
        ".kgGGgk.",
        ".kkkkkk.",
        "........",
    ], 8, 8))

    # 211..212: GATE_CLOSED (8x16 tiled horizontally -> iron bars + red/yellow lock header)
    gate_top = flat_8x8(parse_grid([
        "RRRRyyyy",
        "rrrrRRRR",
        "dls..dls",
        "dls..dls",
        "dls..dls",
        "dls..dls",
        "dls..dls",
        "dls..dls",
    ], 8, 8))
    gate_bot = flat_8x8(parse_grid([
        "dls..dls",
        "dls..dls",
        "dls..dls",
        "dls..dls",
        "dls..dls",
        "dls..dls",
        "llllllll",
        "dddddddd",
    ], 8, 8))

    # 213: GATE_OPEN (8x8 tiled 2x2 -> recessed dark floor grate + bright green open pips)
    gate_open = flat_8x8(parse_grid([
        "kddLLddk",
        "d..kk..d",
        "d..kk..d",
        "k..kk..k",
        "k..kk..k",
        "d..kk..d",
        "d..kk..d",
        "kddGGddk",
    ], 8, 8))

    # 214..217: HEAVY (16x16 riveted iron vault crate with centered gold '2P')
    heavy_16 = parse_grid([
        "................",
        ".llllllllllllls.",
        ".lykddddddddkyl.",
        ".lkddddddddddkl.",
        ".ld.yyyy.yyyy.d.",
        ".ld.y..y.y..y.d.",
        ".ld....y.y..y.d.",
        ".ld.yyyy.yyyy.d.",
        ".ld.y....y....d.",
        ".ld.y....y....d.",
        ".ld.yyyy.y....d.",
        ".lddddddddddddd.",
        ".lkddddddddddkl.",
        ".lykddddddddkyl.",
        ".sssssssssssssk.",
        "................",
    ], 16, 16)

    # 218..221: BLOCK_P1 (16x16 vivid crimson crate with centered white 'P1')
    p1_16 = parse_grid([
        "................",
        ".pppppppppppppR.",
        ".pRRRRRRRRRRRRr.",
        ".pRRRRRRRRRRRRr.",
        ".pR.wwww..ww..r.",
        ".pR.w..w.www..r.",
        ".pR.w..w..ww..r.",
        ".pR.wwww..ww..r.",
        ".pR.w.....ww..r.",
        ".pR.w.....ww..r.",
        ".pR.w....wwww.r.",
        ".pRRRRRRRRRRRRr.",
        ".pRRRRRRRRRRRRr.",
        ".pRRRRRRRRRRRRr.",
        ".Rrrrrrrrrrrrrr.",
        "................",
    ], 16, 16)

    # 222..225: BLOCK_P2 (16x16 vivid royal-azure/cyan crate with centered white 'P2')
    p2_16 = parse_grid([
        "................",
        ".cccccccccccccB.",
        ".cBBBBBBBBBBBBb.",
        ".cBBBBBBBBBBBBb.",
        ".cB.wwww.wwww.b.",
        ".cB.w..w....w.b.",
        ".cB.w..w....w.b.",
        ".cB.wwww.wwww.b.",
        ".cB.w....w....b.",
        ".cB.w....w....b.",
        ".cB.w....wwww.b.",
        ".cBBBBBBBBBBBBb.",
        ".cBBBBBBBBBBBBb.",
        ".cBBBBBBBBBBBBb.",
        ".Bbbbbbbbbbbbbb.",
        "................",
    ], 16, 16)

    tiles = [switch_up, switch_dn, gate_top, gate_bot, gate_open]
    tiles.extend(split_16x16(heavy_16))
    tiles.extend(split_16x16(p1_16))
    tiles.extend(split_16x16(p2_16))
    assert len(tiles) == 17
    for t in tiles:
        assert len(t) == 64
    return tiles

def render_preview(out_path: Path):
    from PIL import Image
    import re
    root = Path(__file__).resolve().parents[1] / "data"
    tiles_txt = (root / "tiles.inc").read_text(encoding="latin1")
    tiles_txt = tiles_txt.replace('#include "title.inc"', (root / "title.inc").read_text(encoding="latin1"))
    body = tiles_txt.split("={", 1)[1].split("};", 1)[0]
    existing = [int(x, 16) for x in re.findall(r"0x[0-9A-Fa-f]{2}", body)]

    coop = build_coop_tiles()
    def rgb(b):
        return (((b & 7) * 255) // 7, (((b >> 3) & 7) * 255) // 7, (((b >> 6) & 3) * 255) // 3)

    # Row 0: Existing Floor(0), Target(0), Block(0), TBlock(0), Wall(0), Ice(Theme3 Floor)
    # Row 1: SWITCH_UP, SWITCH_DN, GATE_CLOSED, GATE_OPEN, HEAVY, P1, P2
    cols = 7
    im = Image.new("RGB", (cols * 18 + 2, 2 * 18 + 2), (24, 24, 32))
    px = im.load()

    def blit8(data, ox, oy):
        for y in range(8):
            for x in range(8):
                px[ox + x, oy + y] = rgb(data[y * 8 + x])

    def blit_existing_mt(mt_idx, col, row):
        ox, oy = 2 + col * 18, 2 + row * 18
        for j in range(2):
            for i in range(2):
                tid = mt_idx * 4 + j * 2 + i
                blit8(existing[tid * 64 : (tid + 1) * 64], ox + i * 8, oy + j * 8)

    # Row 0: reference existing tiles
    for col, mt in enumerate([1, 2, 3, 4, 5, 3*6+1, 4*6+3]):
        blit_existing_mt(mt, col, 0)

    # Row 1: our 7 Co-op 16x16 tiles
    layouts = [
        (coop[0], coop[0], coop[0], coop[0]),     # SWITCH_UP
        (coop[1], coop[1], coop[1], coop[1]),     # SWITCH_DN
        (coop[2], coop[2], coop[3], coop[3]),     # GATE_CLOSED
        (coop[4], coop[4], coop[4], coop[4]),     # GATE_OPEN
        (coop[5], coop[6], coop[7], coop[8]),     # HEAVY
        (coop[9], coop[10], coop[11], coop[12]),  # P1
        (coop[13], coop[14], coop[15], coop[16]), # P2
    ]
    for col, (tl, tr, bl, br) in enumerate(layouts):
        ox, oy = 2 + col * 18, 2 + 18
        blit8(tl, ox, oy)
        blit8(tr, ox + 8, oy)
        blit8(bl, ox, oy + 8)
        blit8(br, ox + 8, oy + 8)

    im.resize((im.width * 6, im.height * 6), Image.NEAREST).save(out_path)
    print(f"Saved preview to {out_path}")

def format_inc(tiles):
    names = [
        "COOP_TILE_SWITCH_UP (209)",
        "COOP_TILE_SWITCH_DN (210)",
        "COOP_TILE_GATE_CLOSED_TOP (211)",
        "COOP_TILE_GATE_CLOSED_BOT (212)",
        "COOP_TILE_GATE_OPEN (213)",
        "COOP_TILE_HEAVY TL (214)", "COOP_TILE_HEAVY TR (215)",
        "COOP_TILE_HEAVY BL (216)", "COOP_TILE_HEAVY BR (217)",
        "COOP_TILE_P1 TL (218)", "COOP_TILE_P1 TR (219)",
        "COOP_TILE_P1 BL (220)", "COOP_TILE_P1 BR (221)",
        "COOP_TILE_P2 TL (222)", "COOP_TILE_P2 TR (223)",
        "COOP_TILE_P2 BL (224)", "COOP_TILE_P2 BR (225)",
    ]
    lines = ["/* Generated by tools/gen_coop_tiles.py: 17 Co-op 8x8 tiles (209..225) */"]
    for idx, (t, nm) in enumerate(zip(tiles, names)):
        lines.append(f"/* {nm} */")
        for r in range(0, 64, 8):
            row = ",".join(f"0x{b:02X}" for b in t[r : r + 8])
            comma = "," if not (idx == len(tiles) - 1 and r == 56) else ""
            lines.append(row + comma)
    return "\n".join(lines) + "\n"

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--preview", type=Path)
    ap.add_argument("--write-inc", type=Path)
    a = ap.parse_args()
    tiles = build_coop_tiles()
    if a.preview:
        render_preview(a.preview)
    if a.write_inc:
        a.write_inc.write_text(format_inc(tiles), encoding="ascii")
        print(f"Wrote {a.write_inc} ({len(tiles)} tiles = {len(tiles)*64} bytes)")

if __name__ == "__main__":
    main()
