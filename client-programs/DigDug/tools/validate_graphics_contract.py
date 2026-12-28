#!/usr/bin/env python3
"""Validate the Dig Dug non-scrolling Mode 13 graphics ABI."""
from __future__ import annotations

import argparse
import re
from pathlib import Path
from typing import Dict, List, Sequence, Tuple

from mode13_sprite_atlas import build_corrected_sprite_tiles
from blit_codec import decode

TILE_BYTES = 32
MODE13_BACKGROUND_ROM_TILES_PER_BANK = 128
MODE13_SPRITE_TILES_PER_BANK = 256
MODE13_MAX_RAM_TILES = 90
GAME_PALETTE = [
    0x00, 0xF6, 0xE1, 0x07, 0x36,
    0x29, 0x0B, 0x2F, 0x1E, 0x1F,
    0x96, 0x8D, 0xB7, 0x67, 0x15,
]
EXPECTED_COUNTS = {
    "ulogo_tiles": 89,
    "title_tiles": 128,
    "game_tiles": 128,
    "sprite_tiles": 246,
    "bonus_sprite_tiles": 44,
}
TITLE_REPLACEMENT_SLOT = 1
TITLE_OVERFLOW_TILE = 128


def require(condition: bool, message: str) -> None:
    if not condition:
        raise RuntimeError(message)


def clean_initializer(body: str) -> str:
    body = re.sub(r"//.*", "", body)
    body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
    body = re.sub(r"^\s*#.*$", "", body, flags=re.M)
    return body


def array_body(path: Path, symbol: str) -> str:
    text = path.read_text(encoding="utf-8", errors="replace")
    match = re.search(
        rf"\b{re.escape(symbol)}\s*\[\s*\][^=]*=\s*\{{(.*?)\}}\s*;",
        text,
        flags=re.S,
    )
    if not match:
        raise RuntimeError(f"missing {symbol} in {path}")
    return match.group(1)


def values_from_text(body: str) -> List[int]:
    return [
        int(token, 0)
        for token in re.findall(
            r"0x[0-9a-fA-F]+|0b[01]+|\b\d+\b", clean_initializer(body)
        )
    ]


def array_values(path: Path, symbol: str) -> List[int]:
    return values_from_text(array_body(path, symbol))


def asm_symbol_values(path: Path, symbol: str) -> List[int]:
    text = path.read_text(encoding="utf-8", errors="replace")
    match = re.search(
        rf"(?m)^{re.escape(symbol)}:\s*$\n(.*?)^\s*\.size\s+{re.escape(symbol)}\s*,",
        text,
        flags=re.S | re.M,
    )
    if not match:
        raise RuntimeError(f"missing assembly symbol {symbol} in {path}")
    return [
        int(token, 0)
        for token in re.findall(r"0x[0-9a-fA-F]+|\b\d+\b", match.group(1))
    ]


def macro_value(text: str, name: str) -> int:
    match = re.search(rf"#define\s+{re.escape(name)}\s+(\d+)u?", text)
    if not match:
        raise RuntimeError(f"missing macro {name}")
    return int(match.group(1))


def parse_map(path: Path, symbol: str) -> Tuple[int, int, List[int]]:
    values = array_values(path, symbol)
    require(len(values) >= 2, f"{symbol} lacks width/height")
    width, height = values[:2]
    payload = values[2:]
    require(len(payload) == width * height,
            f"{symbol} has {len(payload)} cells, expected {width * height}")
    return width, height, payload


def decode_standard_sprite_tile(data: Sequence[int], tile: int) -> List[List[int]]:
    start = tile * TILE_BYTES
    raw = data[start:start + TILE_BYTES]
    require(len(raw) == TILE_BYTES, f"sprite tile {tile} lies outside the atlas")
    pixels: List[List[int]] = []
    for y in range(8):
        row: List[int] = []
        for value in raw[y * 4:(y + 1) * 4]:
            row.extend((value & 0x0F, value >> 4))
        pixels.append(row)
    return pixels


def compose_large_frame(
    sprite_data: Sequence[int],
    sprite_frames: Sequence[int],
    sprite_flags: Sequence[int],
    frame: int,
) -> List[List[int]]:
    require(116 <= frame <= 127, f"frame {frame} is not a 3x3 frame")
    offset = 116 * 4 + (frame - 116) * 9
    canvas = [[15 for _ in range(24)] for _ in range(24)]
    for slot in range(9):
        tile = sprite_frames[offset + slot]
        flags = sprite_flags[offset + slot]
        if tile == 255:
            continue
        pixels = decode_standard_sprite_tile(sprite_data, tile)
        if flags & 1:
            pixels = [list(reversed(row)) for row in pixels]
        if flags & 2:
            pixels = list(reversed(pixels))
        ox = (slot % 3) * 8
        oy = (slot // 3) * 8
        for y, row in enumerate(pixels):
            canvas[oy + y][ox:ox + 8] = row
    return canvas


def horizontal_mirror(pixels: Sequence[Sequence[int]]) -> List[List[int]]:
    return [list(reversed(row)) for row in pixels]


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--project", type=Path, required=True)
    args = parser.parse_args()

    project = args.project.resolve()
    graphics = project / "data" / "graphics"
    inc = graphics / "graphics.inc"
    asm = graphics / "generated_assets.S"
    maps = graphics / "maps" / "generated.inc"

    component_paths: Dict[str, Path] = {
        "ulogo_tiles": graphics / "ddulogo.inc",
        "title_tiles": graphics / "ddtitle.inc",
        "game_tiles": graphics / "ddgametiles.inc",
        "sprite_tiles": graphics / "ddsprites.inc",
    }
    components = {name: array_values(path, name) for name, path in component_paths.items()}
    for name, values in components.items():
        require(len(values) % TILE_BYTES == 0, f"{name} is not whole 8x8 Mode 13 tiles")

    generated = {name: asm_symbol_values(asm, name) for name in EXPECTED_COUNTS}
    for name, count in EXPECTED_COUNTS.items():
        require(len(generated[name]) == count * TILE_BYTES,
                f"{name} contains {len(generated[name])} bytes, expected {count * TILE_BYTES}")

    require(generated["ulogo_tiles"] == components["ulogo_tiles"],
            "generated logo table is stale")

    expected_title = components["title_tiles"][:128 * TILE_BYTES]
    overflow = components["title_tiles"][128 * TILE_BYTES:129 * TILE_BYTES]
    expected_title[TITLE_REPLACEMENT_SLOT * TILE_BYTES:(TITLE_REPLACEMENT_SLOT + 1) * TILE_BYTES] = overflow
    require(generated["title_tiles"] == expected_title,
            "title overflow tile was not preserved in the replacement slot")

    from build_graphics_inc import build_game_background
    expected_game = build_game_background(graphics,components["game_tiles"],components["sprite_tiles"])
    require(generated["game_tiles"] == expected_game,
            "game atlas no longer matches explicit terrain/life source positions")
    corrected_sprites, source_sprite_tiles, corrected_unique_tiles = (
        build_corrected_sprite_tiles(graphics, components["sprite_tiles"])
    )
    require(source_sprite_tiles == 306,
            f"sprite source contains {source_sprite_tiles} tiles, expected 306")
    require(corrected_unique_tiles == len(components["sprite_tiles"]) // TILE_BYTES,
            "corrected sprite ABI no longer parallels gconvert's unique tiles")
    generated["sprite_tiles"] = decode(generated["sprite_tiles"])
    require(generated["sprite_tiles"] == corrected_sprites[:246 * TILE_BYTES],
            "sprite atlas is not standard 4-bpp with transparent color 15")
    require(any((value & 0x0f) == 15 or (value >> 4) == 15
                for value in generated["sprite_tiles"]),
            "sprite atlas contains no transparent color-15 pixels")
    require(any(value == 0xff for value in generated["sprite_tiles"]),
            "sprite atlas contains no fully transparent pixel pairs")

    inc_text = inc.read_text(encoding="utf-8", errors="replace")
    require(macro_value(inc_text, "MODE13_BACKGROUND_ROM_TILES_PER_BANK")
            == MODE13_BACKGROUND_ROM_TILES_PER_BANK,
            "background-bank capacity macro is stale")
    require(macro_value(inc_text, "MODE13_SPRITE_TILES_PER_BANK")
            == MODE13_SPRITE_TILES_PER_BANK,
            "sprite-bank capacity macro is stale")
    require(macro_value(inc_text, "DD_BACKGROUND_TABLE_COUNT") == 3,
            "background table count macro is stale")
    require(macro_value(inc_text, "DD_CONFIGURED_SPRITE_BANK_COUNT") == 2,
            "configured sprite-bank count macro is stale")
    from build_graphics_inc import build_bonus_sprites
    require(decode(generated['bonus_sprite_tiles']) == build_bonus_sprites(graphics),
            "bonus bank does not match source vegetable cells")
    require('SetSpritesTileBank(1, bonus_sprite_tiles)' in (project/'digdug.c').read_text(),
            'bonus sprite bank is not configured')
    require(all(count <= MODE13_BACKGROUND_ROM_TILES_PER_BANK
                for name, count in EXPECTED_COUNTS.items()
                if name != "sprite_tiles"),
            "a background table exceeds Mode 13's seven-bit ROM index")
    require(EXPECTED_COUNTS["sprite_tiles"] <= MODE13_SPRITE_TILES_PER_BANK,
            "sprite bank 0 exceeds its eight-bit tile index")
    require(array_values(inc, "game_palette") == GAME_PALETTE,
            "game palette differs from the ddpalette.png converter order")
    title_palette = array_values(inc, "title_palette")
    require(1 <= len(title_palette) <= 15 and title_palette[0] == 0,
            "title palette must contain 1..15 colors with black at index zero")
    for name, count in EXPECTED_COUNTS.items():
        require(macro_value(inc_text, name.upper().replace("_TILES", "_TILE_COUNT")) == count,
                f"{name} count macro is stale")

    _, _, logo_map = parse_map(maps, "ulogo_map")
    _, _, title_map = parse_map(maps, "title_map")
    require(max(logo_map, default=0) < EXPECTED_COUNTS["ulogo_tiles"],
            "logo map exceeds the logo table")
    require(max(title_map, default=0) < 128, "title map exceeds Mode 13's 7-bit ROM index")
    require(TITLE_OVERFLOW_TILE not in title_map, "title overflow tile was not remapped")
    require(TITLE_REPLACEMENT_SLOT in title_map, "title replacement slot is not used")

    source = (project / "digdug.c").read_text(encoding="utf-8", errors="replace")
    defines = (project / "dd_defines.h").read_text(encoding="utf-8", errors="replace")
    makefile = (project / "default" / "Makefile").read_text(encoding="utf-8", errors="replace")

    tile_maps = array_values(graphics / "maps" / "tilemaps.inc", "meta_tile_maps")
    packed_sprites=asm_symbol_values(asm,"sprite_tiles")
    for tile in (166,167,168):
        require(packed_sprites[tile*32+20:(tile+1)*32]==[255]*12,
                f"horizontal hose tile {tile} violates sparse-blitter row bounds")
    require(len(tile_maps)==84 and max(tile_maps)<=68,
            "terrain meta-tile map must not include the obsolete vegetable/HUD overlap")
    sprite_maps_path = graphics / "maps" / "spritemaps.inc"
    sprite_frames = array_values(sprite_maps_path, "sprite_frames")
    sprite_flags = array_values(sprite_maps_path, "sprite_flags")
    require(len(sprite_frames) == 572,
            f"sprite_frames has {len(sprite_frames)} entries, expected 572")
    require(len(sprite_flags) == len(sprite_frames),
            "sprite_flags must parallel every 2x2 and 3x3 sprite-frame entry")
    require(all(value <= 3 for value in sprite_flags),
            "sprite_flags contains an invalid Mode 13 flip flag")
    require(max(value for value in sprite_frames if value != 255) < 234,
            "a live actor sprite frame exceeds the actor-frame range")
    flame = sprite_frames[104*4:116*4]
    require(any(value != 0 for value in flame),
            "Fygar flame frames are still placeholder tile zero")
    require(set(value for value in flame if value != 255) <= set(range(146,162)),
            "Fygar flame frames reference tiles outside the existing flame artwork")
    require(sprite_flags[78*4:82*4] == [0] * 16,
            "left-facing Pooka frames must not be mirrored")
    require(sprite_flags[82*4:86*4] == [1] * 16,
            "right-facing Pooka frames must be mirrored")
    require(sprite_flags[88*4:93*4] == [0] * 20,
            "left-facing Fygar frames must not be mirrored")
    require(sprite_flags[93*4:98*4] == [1] * 20,
            "right-facing Fygar frames must be mirrored")
    require(sprite_flags[98*4:100*4] == [0] * 8,
            "Fygar ghost frames must not be mirrored")
    require(sprite_flags[104*4:110*4] == [1] * 24,
            "left-facing flame frames must mirror their four tiles")
    require(sprite_flags[110*4:116*4] == [0] * 24,
            "right-facing flame frames should use unflipped source art")
    large_base = 116 * 4
    def large_flag_slice(frame: int) -> List[int]:
        start = large_base + (frame - 116) * 9
        return sprite_flags[start:start + 9]

    for frame in (116, 117, 118, 122, 123, 124):
        require(large_flag_slice(frame) == [0] * 9,
                f"left-facing large frame {frame} must not be mirrored")
    for frame in (119, 120, 121, 125, 126, 127):
        require(large_flag_slice(frame) == [1] * 9,
                f"right-facing large frame {frame} must mirror every tile")
    for left, right in ((116,119), (117,120), (118,121),
                        (122,125), (123,126), (124,127)):
        require(
            compose_large_frame(generated["sprite_tiles"], sprite_frames, sprite_flags, right)
            == horizontal_mirror(
                compose_large_frame(generated["sprite_tiles"], sprite_frames, sprite_flags, left)
            ),
            f"large right frame {right} is not a pixel-perfect mirror of {left}",
        )

    # The ready/game-over overlays are direct sprite-tile maps rather than
    # entries in sprite_frames.  Keep their twelve glyph tiles in the atlas.
    first_font_match = re.search(r"#define\s+FIRST_FONT_SPRITE\s+(\d+)", defines)
    require(first_font_match is not None, "FIRST_FONT_SPRITE is missing")
    first_font_sprite = int(first_font_match.group(1))
    require(first_font_sprite == 234, "ready/game-over sprite glyph base changed")
    for symbol in ("round_start_text_sprite_map", "game_over_text_sprite_map"):
        body = array_body(project / "dd_defines.h", symbol)
        offsets = [int(value) for value in re.findall(r"FFS\s*\+\s*(\d+)", body)]
        direct = [int(value, 0) for value in re.findall(r"(?<![+\w])(?:0x[0-9a-fA-F]+|\d+)", clean_initializer(body))]
        refs = [first_font_sprite + value for value in offsets]
        refs.extend(value for value in direct if value != 255)
        require(refs and max(refs) < EXPECTED_COUNTS["sprite_tiles"],
                f"{symbol} references a sprite glyph trimmed from the atlas")

    require("if(t == 255)" in source or "if (t == 255)" in source,
            "sprite sentinel tile 255 is not rejected before blitting")
    require("GetEnemyDrawY" in source and "e_y[e]-4" in source,
            "Pooka ghost vertical centering helper is missing")
    require("DrawEnemyScore" in source and "e_frame[e] / 10" in source,
            "complete popped-enemy score rendering is missing")
    require("DrawMetaTileCell" in source,
            "meta-tile sentinel-aware cell helper is missing")
    rock_draw = source[source.index('bool UpdateRocks('):source.index('//ROCK_FALL_SPEED')]
    require("DrawMetaTileMapOffset" not in rock_draw,
            "active rock redraw must not put a static rock back into terrain")
    require("#define DD_VRAM_ROM_TILE" in source, "raw Mode 13 ROM-tile helper is missing")
    require("SetSpritesTileBank(0, sprite_tiles)" in source,
            "sprite bank 0 is not configured through the bank-aware Mode 13 API")
    require("SetSpritesTileTable(sprite_tiles)" not in source,
            "obsolete single-table sprite API is still used")
    require("SetFontTilesIndex(128)" not in source,
            "legacy Mode-3 gameplay font still selects Mode 13 RAM tiles")
    require("GAME_GAMEPLAY_FONT_ACTIVE" in source and "GAME_DIGIT_TILE_BASE 94u" in source,
            "safe gameplay-digit path is missing")
    for glyph, tile in (("R", 86), ("O", 87), ("U", 88), ("N", 89),
                        ("D", 90), ("P", 92), ("X", 93)):
        require(array_values(maps,'game_font_tiles')[ord(glyph)-ord('A')]==tile,
                f"gameplay glyph {glyph} is not mapped to tile {tile}")
    require("game_font_tiles[c-'A']" in source,
            'gameplay text does not use the complete generated alphabet')
    require('PSTR("1UP")' in source and 'PSTR("2UP")' not in source,
            "single-player side panel/menu contract is not enforced")
    require("#define DD_MAX_HIGH_SCORES        6" in defines,
            "high-score count must match the six EEPROM entries")
    require("HIGH_SCORE_SCRATCH_TILES" in defines,
            "bounded high-score RAM scratch allocation is missing")
    require("HIGH_SCORE_RAM_BASE" in defines and "ReadPackedHighScore" in source,
            "safe high-score scratch helpers are missing")
    require("rt_base+(i*16)" not in source,
            "legacy high-score initials stride still reads unrelated RAM")
    require("UpdateEEPROM(0);" in source and
            "WriteHighScoreCache(ReadPackedHighScore(HIGH_SCORE_RAM_BASE));" in source and
            "ReadHighScoreCache()" in source,
            "persistent local high score is not loaded into the gameplay panel")
    require("ProcessHighScoreEntries();//single local Hall of Fame entry" in source and
            "UpdateEEPROM(1);" in source,
            "completed games do not persist qualifying local high scores")
    for removed in ("SwapActivePlayer", "inactive_level_snapshot", "player_out_mask",
                    "GAME_IS_2_PLAYER", 'PSTR("2 PLAYERS")', "active_player"):
        require(removed not in source and removed not in defines,
                f"removed alternating-player symbol remains: {removed}")
    require("ReadJoypad(0)" in source,
            "single-player controller routing is missing")
    require('CaptureBonusBackground' not in source and 'RestoreBonusBackground' not in source,
            'bonus sprites must not restore stale terrain snapshots')
    require("DrawMetaTileMap(BONUS_X_OFF,BONUS_Y_OFF,0)" not in source,
            "bonus timeout still erases the underlying playfield to tile zero")
    require("remainder >= 10u" in source and "big < MAP_WIDTH" in source and
            "slot < MAP_WIDTH" in source,
            "rack flowers do not use bounded 7800-style tens/remainder markers")
    require("pgm_read_byte(&KonamiCode[codepos])" in source and
            "sizeof(KonamiCode)" in source,
            "Konami-code reader still treats the byte table as 16-bit entries")
    require("ShowHighScoreScreen(0);" in source and
            "DrawTitleMap();" in source[source.find("if(++idle_ticks > TITLE_SCREEN_TIMEOUT"):],
            "title screen is not rebuilt after the idle high-score display")

    # Catch literal SetTile calls outside Mode 13's legal 0..127 ROM index.
    for match in re.finditer(r"SetTile\s*\([^;]*?,\s*(\d+)\s*\)\s*;", source):
        require(int(match.group(1)) <= 127,
                f"literal SetTile index {match.group(1)} exceeds Mode 13 range")

    require("-DSCROLLING=0" in makefile, "Dig Dug must use linear non-scrolling Mode 13")
    require("-DVRAM_TILES_H=30" in makefile, "full 240-pixel Mode 13 width is missing")
    require("-DVRAM_TILES_V=26" in makefile and "-DSCREEN_TILES_V=26" in makefile,
            "expected full 30x26 Dig Dug Mode 13 geometry")
    require("generated_assets.o" in makefile and "generated_assets.S" in makefile,
            "generated assembly assets are not compiled")
    require("verify_mode13_link.py" in makefile,
            "linked tile-table address verification is not part of the build")
    require("report_mode13_asset_banks.py" in makefile and "asset-report" in makefile,
            "Mode 13 bank-capacity report is not part of the build")
    require("--graphics-inc ../data/graphics/graphics.inc" in makefile,
            "linked-size verification is not driven by the generated asset counts")
    require("--asm-output ../data/graphics/generated_assets.S" in makefile,
            "graphics builder does not emit the assembly table file")
    require("RAM_TILE_BYTE_COUNT        ((TILE_WIDTH*TILE_HEIGHT)/2)" in defines,
            "RAM tile size is not 32 bytes for Mode 13")
    ram_match = re.search(r"-DRAM_TILES_COUNT=(\d+)", makefile)
    require(ram_match is not None, "RAM_TILES_COUNT is missing from the Makefile")
    ram_tiles = int(ram_match.group(1))
    require((ram_tiles & 7) == 0,
            "RAM_TILES_COUNT must be a multiple of eight for Mode 13")
    require(ram_tiles >= 53,
            "RAM tile allocation no longer preserves the prior compositor headroom")
    require(ram_tiles <= MODE13_MAX_RAM_TILES,
            "RAM_TILES_COUNT exceeds Mode 13's renderer budget")
    sprite_ram_match = re.search(r"-DSPRITE_RAM_TILES_COUNT=(\d+)", makefile)
    require(sprite_ram_match is not None,
            "persistent scratch requires an explicit compositor tile limit")
    require(53 <= int(sprite_ram_match.group(1)) <= ram_tiles - 2,
            "sprite allocation must preserve headroom and protect the final two scratch tiles")

    asm_text = asm.read_text(encoding="utf-8", errors="replace")
    require(re.search(r"\.balign 512, 0\s+\.space 256, 0\s+\.global game_tiles",asm_text) is not None,
            "game_tiles lacks the initial 0x100-modulo-0x200 assembly contract")
    for previous,following in (("game_tiles","title_tiles"),("title_tiles","ulogo_tiles")):
        require(len(asm_symbol_values(asm,previous))%512==0,
                f"{previous} size no longer preserves odd-page alignment")
        require(re.search(rf"\.size {previous}, \.-{previous}\s+\.global {following}",asm_text) is not None,
                f"{following} must directly follow the full {previous} table")

    print("Dig Dug Mode 13 graphics contract: PASS")
    for name, count in EXPECTED_COUNTS.items():
        print(f"  {name}: {count} tiles")
    print(f"  title palette: {len(title_palette)} colors")
    print(f"  game palette: {len(GAME_PALETTE)} colors")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
