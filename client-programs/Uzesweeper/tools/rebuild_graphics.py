#!/usr/bin/env python3
"""Repack stock gconvert 8bpp arrays into Uzesweeper's split include layout.

Stock gconvert reads indexed PNG-8 pixels and emits their palette-index bytes.
This script performs no color conversion.  It restores the split GameTiles
layout (graphics/grid/number/font), appends the checkpoint-18 background face
bank, and retains the map/constant tables from templates.
"""
from __future__ import annotations

import argparse
import re
from pathlib import Path

CRLF = "\r\n"


def parse_gconvert_array(path: Path, var: str) -> list[int]:
    text = path.read_text(encoding="ascii", errors="strict")
    # Do not depend on gconvert's C element type.  Releases have emitted the
    # same byte array with different declarations (for example ``char`` versus
    # an explicitly unsigned 8-bit type).  The generated variable name, array
    # initializer and byte count are the stable contract we care about here.
    m = re.search(
        r"\b" + re.escape(var) + r"\s*\[[^\]]*\][^=\{;]*=\s*\{(.*?)\};",
        text,
        re.S,
    )
    if not m:
        raise SystemExit(f"{path}: cannot find gconvert array {var}")
    # Hex formatting is not semantically significant; accept one- or two-digit
    # byte spellings while still validating the exact expected array length.
    values = [int(x, 16) for x in re.findall(r"0[xX]([0-9A-Fa-f]{1,2})(?![0-9A-Fa-f])", m.group(1))]
    if any(v > 0xFF for v in values):
        raise SystemExit(f"{path}: value outside 8bpp range in {var}")
    return values


def row(data: list[int]) -> str:
    return "  " + ",".join(f"0x{x:02X}" for x in data) + "," + CRLF


def normal_tiles(data: list[int], count: int, start_label: int = 0) -> str:
    if len(data) != count * 64:
        raise SystemExit(f"expected {count * 64} tile bytes, got {len(data)}")
    out: list[str] = []
    for t in range(count):
        out.append(f"/* tile {t + start_label} */{CRLF}{CRLF}")
        tile = data[t * 64 : (t + 1) * 64]
        for y in range(8):
            out.append(row(tile[y * 8 : (y + 1) * 8]))
    return "".join(out).rstrip("\r\n")


def game_sprites(data: list[int]) -> str:
    if len(data) != 3 * 64:
        raise SystemExit(f"GameSprites: expected 192 bytes, got {len(data)}")
    labels = ("//solo pointer", "//P1 red pointer", "//P2 blue pointer")
    out: list[str] = []
    for t in range(3):
        if t:
            out.append(CRLF)
        out.append(labels[t] + CRLF)
        tile = data[t * 64 : (t + 1) * 64]
        for y in range(8):
            out.append(row(tile[y * 8 : (y + 1) * 8]))
    return "".join(out)


def game_tiles_head(data: list[int]) -> str:
    if len(data) != 30 * 64:
        raise SystemExit(f"GameTiles head: expected 1920 bytes, got {len(data)}")
    out: list[str] = []
    # Historical source has an initial base tile labelled tile 0, then another
    # tile 0 followed by tiles 1..28. Preserve that formatting byte-for-byte.
    tile = data[:64]
    out.append(CRLF + "/* tile 0 */" + CRLF + CRLF)
    for y in range(8):
        out.append(row(tile[y * 8 : (y + 1) * 8]))
    out.append(CRLF + CRLF)
    for t in range(1, 30):
        out.append(f"/* tile {t - 1} */{CRLF}{CRLF}")
        tile = data[t * 64 : (t + 1) * 64]
        for y in range(8):
            out.append(row(tile[y * 8 : (y + 1) * 8]))
    return "".join(out)


def title_tiles(data: list[int]) -> str:
    if len(data) != 139 * 64:
        raise SystemExit(f"TitleTiles: expected 8896 bytes, got {len(data)}")
    out: list[str] = [CRLF]
    tile = data[:64]
    for y in range(8):
        out.append(row(tile[y * 8 : (y + 1) * 8]))
    for t in range(1, 139):
        out.append(f"/* tile {t - 1} */{CRLF}{CRLF}")
        tile = data[t * 64 : (t + 1) * 64]
        for y in range(8):
            out.append(row(tile[y * 8 : (y + 1) * 8]))
    return "".join(out).rstrip("\r\n")


def write_ascii(path: Path, text: str) -> None:
    path.write_bytes(text.encode("ascii"))


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--data-dir", default="../data")
    args = ap.parse_args()
    d = Path(args.data_dir)
    gfx = d / ".gfx"

    sprites = parse_gconvert_array(gfx / "sprites.gconvert.inc", "GameSprites")
    tiles = parse_gconvert_array(gfx / "tiles.gconvert.inc", "GameTiles")
    title = parse_gconvert_array(gfx / "title.gconvert.inc", "TitleTiles")

    if len(sprites) != 3 * 64:
        raise SystemExit(f"GameSprites: expected 192 bytes (3 cursor tiles), got {len(sprites)}")
    if len(tiles) != 199 * 64:
        raise SystemExit(f"GameTiles: expected 12736 bytes (199 tiles), got {len(tiles)}")
    if len(title) != 141 * 64:
        raise SystemExit(f"TitleTiles: expected 9024 bytes (141 tiles), got {len(title)}")

    gt = (d / "graphics.template.inc").read_bytes().decode("latin1")
    if (gt.count("@@GAME_SPRITES@@") != 1 or gt.count("@@GAME_TILES_HEAD@@") != 1 or
            gt.count("@@FACE_TILES@@") != 1):
        raise SystemExit("graphics.template.inc markers missing or duplicated")
    gt = gt.replace("@@GAME_SPRITES@@", game_sprites(sprites))
    gt = gt.replace("@@GAME_TILES_HEAD@@", game_tiles_head(tiles[: 30 * 64]))
    gt = gt.replace("@@FACE_TILES@@", normal_tiles(tiles[171 * 64 : 199 * 64], 28, 171))
    write_ascii(d / "graphics.inc", gt)
    write_ascii(d / "grid.inc", normal_tiles(tiles[30 * 64 : 105 * 64], 75))
    write_ascii(d / "number.inc", normal_tiles(tiles[105 * 64 : 131 * 64], 26))
    write_ascii(d / "font.inc", normal_tiles(tiles[131 * 64 : 171 * 64], 40))

    tt = (d / "title.template.inc").read_bytes().decode("latin1")
    if tt.count("@@TITLE_TILES@@") != 1:
        raise SystemExit("title.template.inc marker missing or duplicated")
    # The old title-only face bank becomes A..Z for the mode menu. Keep
    # the logo and its solid white blank; match the font background to it.
    title = title[:113 * 64] + [255 if v == 246 else v for v in tiles[145 * 64:171 * 64]]
    tt = tt.replace("@@TITLE_TILES@@", title_tiles(title))
    write_ascii(d / "title.inc", tt)
    from compact_title import compact_title
    compact_title(d)
    from compact_background import compact_background
    compact_background(d)


if __name__ == "__main__":
    main()
