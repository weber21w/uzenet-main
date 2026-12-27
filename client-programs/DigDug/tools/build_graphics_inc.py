#!/usr/bin/env python3
"""Build the Dig Dug Mode 13 graphics ABI from gconvert components.

Mode 13 background tables have two important constraints that ordinary C
PROGMEM arrays do not enforce:

* only tile indices 0..127 are addressable from VRAM;
* the table base must be at address 0x100 modulo 0x200 because the scanline
  renderer supplies the low nine address bits itself.

This builder therefore emits background and sprite pixels as assembly, while
keeping palettes and declarations in graphics.inc.  It also keeps the legacy
manual tile maps stable by constructing the exact 128-tile gameplay atlas they
expect.
"""
from __future__ import annotations

import argparse
import re
from pathlib import Path
from typing import Iterable, List, Optional, Sequence, Tuple

from mode13_sprite_atlas import build_corrected_sprite_tiles, read_indexed_png, EXTENDED_TO_STANDARD, _tiles_from_pixels
from blit_codec import STANDARD_TO_EXTENDED
from blit_codec import encode


def title_font_tiles(gdir: Path, encoded: Sequence[int]) -> List[int]:
    """Locate source-sheet glyphs in the converter's deduplicated atlas."""
    width, height, pixels = read_indexed_png(gdir / "ddtitle.png")
    unique = []
    indices = []
    for ty in range(height // 8):
        for tx in range(width // 8):
            tile = tuple(pixels[(ty*8+y)*width+tx*8+x] for y in range(8) for x in range(8))
            if tile not in unique:
                unique.append(tile)
            indices.append(unique.index(tile))
    if len(unique)*TILE_BYTES != len(encoded):
        raise RuntimeError("title source deduplication differs from converter")
    # Verify every recovered tile against converter pixels, including ordering.
    palette = try_extract_values(gdir / "ddtitle.inc", ("title_palette",))
    def rgb233(rgb):
        r, g, b = rgb
        return (r >> 5) | ((g >> 5) << 3) | ((b >> 6) << 6)
    for index, tile in enumerate(unique):
        decoded = []
        for byte in encoded[index*32:(index+1)*32]:
            pair = EXTENDED_TO_STANDARD[byte]
            decoded.extend((palette[pair & 15], palette[pair >> 4]))
        if decoded != [rgb233(rgb) for rgb in tile]:
            raise RuntimeError(f"title converter pixel mismatch at tile {index}")
    return [indices[16+i] for i in range(10)] + [indices[width//8+i] for i in range(26)]

TILE_BYTES = 32
MODE13_BACKGROUND_TILE_LIMIT = 128
GAME_SOURCE_TILE_COUNT = 104
GAME_SPRITE_EXTENSION_TILE_COUNT = 24
SPRITE_USED_TILE_COUNT = 246
TITLE_REPLACEMENT_SLOT = 1
TITLE_OVERFLOW_TILE = 128

# Converter-matched Uzebox BGR233 palette produced from ddpalette.png.
# The generated Mode 13 tile bytes index this exact color order; substituting
# the older hand-written graphics.inc order recolors every background and
# sprite globally.
GAME_PALETTE = [
    0x00, 0xF6, 0xE1, 0x07, 0x36,
    0x29, 0x0B, 0x2F, 0x1E, 0x1F,
    0x96, 0x8D, 0xB7, 0x67, 0x15,
]

TITLE_PALETTE_FALLBACK = [0x00, 0xF6, 0x81, 0xAD, 0x1F, 0x88, 0x07]


def clean_initializer(body: str) -> str:
    body = re.sub(r"//.*", "", body)
    body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
    body = re.sub(r"^\s*#.*$", "", body, flags=re.M)
    return body


def extract_initializer(path: Path, symbol: str) -> str:
    text = path.read_text(encoding="utf-8", errors="replace")
    match = re.search(
        rf"\b{re.escape(symbol)}\s*\[\s*\][^=]*=\s*\{{(.*?)\}}\s*;",
        text,
        flags=re.S,
    )
    if not match:
        raise RuntimeError(f"could not find array {symbol!r} in {path}")
    return match.group(1)


def extract_values(path: Path, symbol: str) -> List[int]:
    body = clean_initializer(extract_initializer(path, symbol))
    values = [
        int(token, 0)
        for token in re.findall(r"0x[0-9a-fA-F]+|0b[01]+|\b\d+\b", body)
    ]
    if any(value > 0xFF for value in values):
        raise RuntimeError(f"{symbol} contains a value outside one byte")
    return values


def try_extract_values(path: Path, symbols: Tuple[str, ...]) -> Optional[List[int]]:
    for symbol in symbols:
        try:
            return extract_values(path, symbol)
        except RuntimeError:
            pass
    return None


def extract_map(path: Path, symbol: str) -> Tuple[int, int, List[int]]:
    values = extract_values(path, symbol)
    if len(values) < 2:
        raise RuntimeError(f"map {symbol} has no width/height header")
    width, height = values[0], values[1]
    payload = values[2:]
    if len(payload) != width * height:
        raise RuntimeError(
            f"map {symbol} has {len(payload)} cells, expected {width * height}"
        )
    return width, height, payload


def require_tiles(values: Sequence[int], name: str) -> int:
    if len(values) % TILE_BYTES:
        raise RuntimeError(f"{name} is not a whole set of Mode 13 tiles")
    return len(values) // TILE_BYTES


def format_c_values(values: Iterable[int], per_line: int = 15) -> str:
    vals = list(values)
    lines = []
    for start in range(0, len(vals), per_line):
        lines.append(" " + ", ".join(f"0x{value:02x}" for value in vals[start:start + per_line]))
    return ",\n".join(lines)


def format_asm_bytes(values: Sequence[int], per_line: int = 16) -> str:
    lines = []
    for start in range(0, len(values), per_line):
        chunk = values[start:start + per_line]
        lines.append("\t.byte " + ", ".join(f"0x{value:02x}" for value in chunk))
    return "\n".join(lines)


def emit_aligned_background(symbol: str, values: Sequence[int], align: bool = True) -> str:
    return "\n".join(([
        "\t.balign 512, 0", "\t.space 256, 0",
    ] if align else []) + [
        f"\t.global {symbol}",
        f"\t.type {symbol}, @object",
        f"{symbol}:",
        format_asm_bytes(values),
        f"\t.size {symbol}, .-{symbol}",
        "",
    ])


def build_game_background(gdir: Path, game_source: Sequence[int], sprite_source: Sequence[int]) -> List[int]:
    """Honor logical terrain IDs without inheriting converter blank insertion."""
    width,height,pixels=read_indexed_png(gdir/'ddgametiles.png')
    _,_,palette=read_indexed_png(gdir/'ddpalette.png')
    raw=_tiles_from_pixels(width,height,pixels,palette,corrected=False)
    if (width,height,len(raw)) != (16,432,108):
        raise RuntimeError('game source sheet layout changed')
    game=list(game_source)+list(sprite_source[:24*TILE_BYTES])
    def put(slot, source):
        game[slot*32:(slot+1)*32]=[STANDARD_TO_EXTENDED[pair] for pair in raw[source]]
    put(0,0)
    for depth in range(4):
        # Four rock quadrants, one dirt tile, then twelve tunnel fragments.
        # The left column beside the right-hand dirt swatch is matte.
        for logical,part in enumerate([0,1,2,3,5,*range(6,18)]):
            put(1+depth*17+logical,2+depth*18+part)
    for flower in range(12):
        put(69+flower,74+flower)
    # Dedicated 16x16 life icon in the background sheet, not player pump art.
    for quadrant in range(4):
        put(124+quadrant,86+quadrant)
    # Retain existing ROUND/digit art and use the former vegetable slots for
    # the missing letters. Title-sheet letter masks become gameplay red ink.
    tw,_,title_pixels=read_indexed_png(gdir/'ddtitle.png')
    existing=set('ROUND PX'.replace(' ',''))
    mapping=game_font_mapping()
    for n,letter in enumerate('ABCDEFGHIJKLMNOPQRSTUVWXYZ'):
        if letter in existing:
            continue
        glyph=[]
        for y in range(8):
            for x in range(0,8,2):
                low=3 if title_pixels[(8+y)*tw+n*8+x]!=(0,0,0) else 0
                high=3 if title_pixels[(8+y)*tw+n*8+x+1]!=(0,0,0) else 0
                glyph.append(STANDARD_TO_EXTENDED[low|(high<<4)])
        slot=mapping[n]
        game[slot*32:(slot+1)*32]=glyph
    dash=[STANDARD_TO_EXTENDED[((3 if 1<=x<=5 and y==3 else 0)|
                                ((3 if 1<=x+1<=5 and y==3 else 0)<<4))]
          for y in range(8) for x in range(0,8,2)]
    game[118*32:119*32]=dash
    return game


def actor_frame_flags(gdir: Path) -> List[int]:
    expanded = extract_values(gdir / "maps" / "spritemaps.inc", "sprite_flags")
    if len(expanded) != 572:
        raise RuntimeError("actor flag map must contain 116 small and 12 large frames")
    result = []
    offset = 0
    for frame in range(128):
        count = 4 if frame < 116 else 9
        group = expanded[offset:offset+count]
        if len(set(group)) != 1:
            raise RuntimeError(f"actor frame {frame} has mixed per-tile flags")
        result.append(group[0])
        offset += count
    return result


def game_font_mapping() -> List[int]:
    existing={'R':86,'O':87,'U':88,'N':89,'D':90,'P':92,'X':93}
    free=iter([*range(81,86),*range(104,118)])
    return [existing[letter] if letter in existing else next(free) for letter in 'ABCDEFGHIJKLMNOPQRSTUVWXYZ']


def build_bonus_sprites(gdir: Path) -> List[int]:
    width,height,pixels=read_indexed_png(gdir/'ddsprites.png')
    _,_,palette=read_indexed_png(gdir/'ddpalette.png')
    raw=_tiles_from_pixels(width,height,pixels,palette,corrected=True)
    if (width,height,len(raw)) != (16,1224,306):
        raise RuntimeError('bonus source sheet layout changed')
    return [pair for tile in raw[262:306] for pair in tile]


def emit_map(symbol: str, width_macro: str, height_macro: str,
             width: int, height: int, payload: Sequence[int]) -> str:
    values = [width, height, *payload]
    return "\n".join([
        f"#define {width_macro} {width}",
        f"#define {height_macro} {height}",
        f"const char {symbol}[] PROGMEM ={{",
        format_c_values(values, per_line=20),
        "};",
    ])


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--graphics-dir", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True,
                        help="generated graphics.inc declarations/palettes")
    parser.add_argument("--asm-output", type=Path, required=True,
                        help="generated Mode 13 tile data assembly")
    parser.add_argument("--maps-output", type=Path, required=True)
    args = parser.parse_args()

    gdir = args.graphics_dir
    ulogo = extract_values(gdir / "ddulogo.inc", "ulogo_tiles")
    title_source = extract_values(gdir / "ddtitle.inc", "title_tiles")
    title_font = title_font_tiles(gdir, title_source)
    if TITLE_REPLACEMENT_SLOT in title_font:
        raise RuntimeError("title overflow replacement overwrites a font glyph")
    game_source = extract_values(gdir / "ddgametiles.inc", "game_tiles")
    sprite_source = extract_values(gdir / "ddsprites.inc", "sprite_tiles")

    ulogo_count = require_tiles(ulogo, "ulogo_tiles")
    title_source_count = require_tiles(title_source, "title_tiles")
    game_source_count = require_tiles(game_source, "game_tiles")
    sprite_source_count = require_tiles(sprite_source, "sprite_tiles")

    if title_source_count != 129:
        raise RuntimeError(f"expected 129 generated title tiles, got {title_source_count}")
    if game_source_count != GAME_SOURCE_TILE_COUNT:
        raise RuntimeError(
            f"expected {GAME_SOURCE_TILE_COUNT} generated game tiles, got {game_source_count}"
        )
    if sprite_source_count < SPRITE_USED_TILE_COUNT:
        raise RuntimeError(
            f"sprite source has {sprite_source_count} tiles; {SPRITE_USED_TILE_COUNT} required"
        )

    # Mode 13 can address only 128 background tiles.  The title's one overflow
    # tile is copied into the footer-dot slot, preserving the logo artwork
    # and the full alphabet. The footer dot is omitted from the map below.
    title = list(title_source[:MODE13_BACKGROUND_TILE_LIMIT * TILE_BYTES])
    replacement = title_source[
        TITLE_OVERFLOW_TILE * TILE_BYTES:(TITLE_OVERFLOW_TILE + 1) * TILE_BYTES
    ]
    title[
        TITLE_REPLACEMENT_SLOT * TILE_BYTES:(TITLE_REPLACEMENT_SLOT + 1) * TILE_BYTES
    ] = replacement

    # Terrain, flowers and reserve lives use explicit source positions.
    # Do not inherit gconvert's inserted blank tile or borrow player pump art.
    game = build_game_background(gdir, game_source, sprite_source)
    if require_tiles(game, "game_tiles") != MODE13_BACKGROUND_TILE_LIMIT:
        raise RuntimeError("game atlas did not resolve to exactly 128 tiles")

    # gconvert's mode13-extended output is retained as the stable tile-number
    # and gameplay-background-extension ABI.  Sprite pixels themselves must be
    # standard packed 4-bpp, with color 15 transparent.  Re-encode the source
    # sheet while preserving every existing unique tile number.
    corrected_sprites, source_sprite_tiles, corrected_unique_tiles = (
        build_corrected_sprite_tiles(gdir, sprite_source)
    )
    if corrected_unique_tiles != sprite_source_count:
        raise RuntimeError(
            f"corrected sprite ABI has {corrected_unique_tiles} tiles; "
            f"gconvert has {sprite_source_count}"
        )
    if source_sprite_tiles != 306:
        raise RuntimeError(
            f"expected 306 source sprite tiles, got {source_sprite_tiles}"
        )

    # Normal actor frames occupy tiles below 234, while the hand-authored
    # PLAYER 1 READY / GAME OVER sprite text uses glyph tiles 234..245.
    # Tiles 246..290 are not referenced and can be trimmed safely.
    sprites = list(corrected_sprites[:SPRITE_USED_TILE_COUNT * TILE_BYTES])

    title_palette = try_extract_values(
        gdir / "ddtitle.inc", ("title_palette", "game_palette")
    ) or TITLE_PALETTE_FALLBACK

    graphics_inc = "\n".join([
        "/* Auto-generated by tools/build_graphics_inc.py. */",
        "/* Pixel arrays live in generated_assets.S to enforce Mode 13 address contracts. */",
        "",
        "extern const char ulogo_tiles[];",
        "extern const char title_tiles[];",
        "extern const char game_tiles[];",
        "extern const char sprite_tiles[];",
        "extern const char bonus_sprite_tiles[];",
        "",
        f"#define MODE13_BACKGROUND_ROM_TILES_PER_BANK {MODE13_BACKGROUND_TILE_LIMIT}u",
        "#define MODE13_SPRITE_TILES_PER_BANK 256u",
        "#define DD_BACKGROUND_TABLE_COUNT 3u",
        "#define DD_CONFIGURED_SPRITE_BANK_COUNT 2u",
        "#define BONUS_SPRITE_TILE_COUNT 44u",
        f"#define ULOGO_TILE_COUNT {ulogo_count}u",
        f"#define TITLE_TILE_COUNT {MODE13_BACKGROUND_TILE_LIMIT}u",
        f"#define GAME_TILE_COUNT {MODE13_BACKGROUND_TILE_LIMIT}u",
        f"#define SPRITE_TILE_COUNT {SPRITE_USED_TILE_COUNT}u",
        f"#define DD_TOTAL_STORED_TILE_COUNT "
        f"({ulogo_count}u+{MODE13_BACKGROUND_TILE_LIMIT}u+"
        f"{MODE13_BACKGROUND_TILE_LIMIT}u+{SPRITE_USED_TILE_COUNT}u+44u)",
        f"#define TITLE_OVERFLOW_REMAP_TILE {TITLE_REPLACEMENT_SLOT}u",
        "#define GAME_DASH_TILE 118u",
        "",
        "const unsigned char title_palette[] PROGMEM={",
        format_c_values(title_palette),
        "};",
        "",
        "const unsigned char game_palette[] PROGMEM={",
        format_c_values(GAME_PALETTE),
        "};",
        "",
    ])
    args.output.write_text(graphics_inc, encoding="utf-8")

    asm = "\n".join([
        "/* Auto-generated by tools/build_graphics_inc.py. */",
        "/* Background symbols are deliberately 0x100 modulo 0x200. */",
        "\t.section .progmem.data.dd_mode13_assets, \"a\", @progbits",
        emit_aligned_background("game_tiles", game),
        # Full 128-tile tables occupy 4096 bytes, preserving the odd-page
        # address without another alignment gap. Keep the shorter logo last.
        emit_aligned_background("title_tiles", title, False),
        emit_aligned_background("ulogo_tiles", ulogo, False),
        "\t.balign 2, 0",
        "\t.global sprite_tiles",
        "\t.type sprite_tiles, @object",
        "sprite_tiles:",
        format_asm_bytes(encode(sprites)),
        "\t.size sprite_tiles, .-sprite_tiles",
        "\t.balign 2, 0",
        "\t.global bonus_sprite_tiles",
        "\t.type bonus_sprite_tiles, @object",
        "bonus_sprite_tiles:",
        format_asm_bytes(encode(build_bonus_sprites(gdir))),
        "\t.size bonus_sprite_tiles, .-bonus_sprite_tiles",
        "",
    ])
    args.asm_output.write_text(asm, encoding="utf-8")

    uw, uh, umap = extract_map(gdir / "ddulogo.inc", "ulogo_map")
    tw, th, tmap = extract_map(gdir / "ddtitle.inc", "title_map")
    # Slot 1 is the tiny footer decimal-point tile. Omit that dot to fit
    # the complete alphabet plus all logo artwork into the 128-tile bank.
    # Slot 37 is Z and must remain available for initials.
    tmap = [0 if value == TITLE_REPLACEMENT_SLOT else value for value in tmap]
    tmap = [
        TITLE_REPLACEMENT_SLOT if value == TITLE_OVERFLOW_TILE else value
        for value in tmap
    ]
    if max(tmap, default=0) >= MODE13_BACKGROUND_TILE_LIMIT:
        raise RuntimeError("title map still contains a tile outside the Mode 13 range")

    maps_text = "\n\n".join([
        "/* Auto-generated by tools/build_graphics_inc.py. */",
        emit_map("ulogo_map", "ULOGO_MAP_WIDTH", "ULOGO_MAP_HEIGHT", uw, uh, umap),
        emit_map("title_map", "TITLE_MAP_WIDTH", "TITLE_MAP_HEIGHT", tw, th, tmap),
        "/* Digits 0..9, then uppercase A..Z, recovered from source glyph rows. */\n"
        "const uint8_t title_font_tiles[] PROGMEM = {\n" + format_c_values(title_font) + "\n};",
        "const uint8_t game_font_tiles[] PROGMEM = {\n" + format_c_values(game_font_mapping()) + "\n};",
        "/* Every quadrant in an actor frame uses the same flags. */\n"
        "const uint8_t sprite_frame_flags[] PROGMEM = {\n" + format_c_values(actor_frame_flags(gdir)) + "\n};",
    ]) + "\n"
    args.maps_output.write_text(maps_text, encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
