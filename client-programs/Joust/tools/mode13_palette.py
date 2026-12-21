#!/usr/bin/env python3
"""Mode 13 palette and pixel-pair encoding helpers for Joust.

Mode 13's 15-colour EXTENDED_PALETTE format does not store two nibbles
in each background tile byte. Each byte is an index into a 256-byte
palette LUT, and the LUT entry at N / N+1 supplies the two pixels.
Sprite source graphics stay in standard 4bpp form with pixel 0 in the
low nibble, pixel 1 in the high nibble, and colour 0xF transparent.
"""
from __future__ import annotations

from typing import Dict, Iterable, Sequence, Tuple
from pathlib import Path
import json
from joust_color_quantizer import quantize_ramp

MODE13_COLOR_COUNT = 15
MODE13_TRANSPARENT_SPRITE = 0x0F
MODE13_ENCODING_EXTENDED = "extended"
MODE13_ENCODING_STANDARD = "standard"

# Official Mode 13 15-colour palette-index sequence. Consecutive values
# cover every ordered pair from 0..14 exactly once (cyclically).
PALETTE_ENCODING_TABLE: Tuple[int, ...] = (
    0x0,0x0,0x1,0x1,0x2,0x2,0x3,0x3,0x4,0x4,0x5,0x5,0x6,0x6,0x7,
    0x7,0x8,0x8,0x9,0x9,0xA,0xA,0xB,0xB,0xC,0xC,0xD,0xD,0xE,0xE,
    0x1,0x3,0x5,0x7,0x9,0xB,0xD,0x2,0x4,0x6,0x8,0xA,0xC,0xE,0x2,
    0x5,0x8,0xB,0xE,0x3,0x6,0x9,0xC,0x1,0x4,0x7,0xA,0xD,0x1,0x5,
    0x9,0xD,0x3,0x7,0xB,0x2,0x6,0xA,0xE,0x4,0x8,0xC,0x2,0x7,0xC,
    0x3,0x8,0xD,0x4,0x9,0xE,0x5,0xA,0x1,0x6,0xB,0x1,0x7,0xD,0x5,
    0xB,0x3,0x9,0x2,0x8,0xE,0x6,0xC,0x4,0xA,0x2,0x9,0x1,0x8,0x3,
    0xA,0x4,0xB,0x5,0xC,0x6,0xD,0x7,0xE,0x7,0x1,0x9,0x3,0xB,0x4,
    0xC,0x5,0xD,0x6,0xE,0x8,0x2,0xA,0x3,0xC,0x7,0x2,0xB,0x6,0x1,
    0xA,0x5,0xE,0x9,0x4,0xD,0x8,0x1,0xB,0x7,0x3,0xD,0x9,0x5,0x2,
    0xC,0x8,0x4,0xE,0xA,0x6,0x2,0xD,0xA,0x7,0x4,0x1,0xC,0x9,0x6,
    0x3,0xE,0xB,0x8,0x5,0x1,0xD,0xB,0x9,0x7,0x5,0x3,0x2,0xE,0xC,
    0xA,0x8,0x6,0x4,0x2,0x1,0xE,0xD,0xC,0xB,0xA,0x9,0x8,0x7,0x6,
    0x5,0x4,0x3,0x1,0x0,0x2,0x0,0x3,0x0,0x4,0x0,0x5,0x0,0x6,0x0,
    0x7,0x0,0x8,0x0,0x9,0x0,0xA,0x0,0xB,0x0,0xC,0x0,0xD,0x0,0xE,0x0,
)

if len(PALETTE_ENCODING_TABLE) != 226:
    raise RuntimeError(f"Mode 13 palette sequence must have 226 entries, got {len(PALETTE_ENCODING_TABLE)}")


def _build_standard_to_extended() -> Tuple[int, ...]:
    pair_to_index: Dict[Tuple[int, int], int] = {}
    n = len(PALETTE_ENCODING_TABLE)
    for i in range(n - 1):
        first = PALETTE_ENCODING_TABLE[i]
        second = PALETTE_ENCODING_TABLE[i + 1]
        pair_to_index.setdefault((first, second), i)
    if len(pair_to_index) != MODE13_COLOR_COUNT * MODE13_COLOR_COUNT:
        raise RuntimeError(f"Mode 13 sequence does not cover all ordered pairs: {len(pair_to_index)}")
    out = []
    for standard in range(256):
        first = standard & 0x0F
        second = (standard >> 4) & 0x0F
        if first >= MODE13_COLOR_COUNT or second >= MODE13_COLOR_COUNT:
            out.append(0)
        else:
            out.append(pair_to_index[(first, second)])
    return tuple(out)


def _build_extended_to_standard() -> Tuple[int, ...]:
    out = [0] * 256
    n = len(PALETTE_ENCODING_TABLE)
    for i in range(n - 1):
        first = PALETTE_ENCODING_TABLE[i]
        second = PALETTE_ENCODING_TABLE[i + 1]
        out[i] = ((second & 0x0F) << 4) | (first & 0x0F)
    return tuple(out)


STANDARD_TO_EXTENDED_TABLE = _build_standard_to_extended()
EXTENDED_TO_STANDARD_TABLE = _build_extended_to_standard()

# Fifteen DAC colours selected from the ROM's NTSC game palettes. Index 12
# stays white for the sprite-local invulnerability compositor.
MODE13_PALETTE_RGB332: Tuple[int, ...] = tuple(json.loads(
    (Path(__file__).resolve().parents[1]/'assets/joust_mode13_palette.json').read_text())['rgb332'])
if len(MODE13_PALETTE_RGB332) != 15 or len(set(MODE13_PALETTE_RGB332)) != 15:
    raise ValueError('Joust requires exactly 15 distinct DAC colours')
if MODE13_PALETTE_RGB332[0] != 0 or MODE13_PALETTE_RGB332[12] != 255:
    raise ValueError('Black / invulnerability-white palette slots moved')
MODE13_PALETTE_NAMES: Tuple[str, ...] = (
    'black','player_cyan','olive','player_yellow','rider_magenta','gray','rider_blue',
    'platform_shadow','dark_olive','platform_gold','lava_orange','lava_red','white','player_green','light_olive',
)
# Preserve the enemy bird's three distinct shades. Brown egg/pterry shadows
# share dark red instead of spending this slot and flattening enemy shading.
# MARIA palette entries come from GamePalette and SetPlayerPaletteInRam.
# The low two PNG index bits preserve the original 160A pixel value.
ROLE_NTSC = {
    'platform': (0x1A,0x10,0x14), 'bridge': (0x1A,0x10,0x14), 'lava': (0,0x29,0x32),
    'player0': (0x15,0xA9,0x85), 'player1': (0x0D,0x1C,0x44),
    'hud_player0': (0x1E,)*3, 'hud_player1': (0xBC,)*3,
    'bounder': (0x16,0xE3,0xE8), 'hunter': (0x16,0xE3,0xE8), 'shadowlord': (0x16,0xE3,0xE8),
    'player_rider': (0x1E,0xBC,0), 'enemy_rider': (0x46,9,0x84),
    'player0_spawn': (0x15,0xA9,0x85), 'player1_spawn': (0x0D,0x1C,0x44), 'enemy_spawn': (0x39,0x0D,0x33),
    'egg': (0x39,0x0D,0x33), 'pterry': (0x39,0x0D,0x33), 'pterry_alt': (0x1A,0x10,0x14),
    'troll': (0x1A,0x10,0x14), 'effect': (0x1E,0xBC,0), 'dissolve': (0x1A,0x10,0x14),
    'hud': (0x0D,)*3,
}
_NTSC_RGB = json.loads((Path(__file__).resolve().parents[1]/'assets/atari7800_ntsc_palette.json').read_text())['rgb']
_DAC_RGB = tuple((round(((v>>5)&7)*255/7),round(((v>>2)&7)*255/7),round((v&3)*255/3)) for v in MODE13_PALETTE_RGB332)
BACKGROUND_DAC = {0x00:0x00, 0x09:0xB6, 0x10:0x20, 0x14:0x6C,
                  0x1A:0xD9, 0x29:0xF5, 0x32:0x60}
_BACKGROUND_SLOTS = {code:MODE13_PALETTE_RGB332.index(value) for code,value in BACKGROUND_DAC.items()}
_RAMP_MAP = {codes: quantize_ramp(codes, _NTSC_RGB, _DAC_RGB, _BACKGROUND_SLOTS) for codes in set(ROLE_NTSC.values())}
ROLE_RAMPS: Dict[str, Tuple[int,int,int]] = {role: _RAMP_MAP[codes] for role,codes in ROLE_NTSC.items()}
# Scenery and sprites must agree for the same MARIA ink. Map scenery's inks
# together rather than undoing the ramp's contrast with independent rounding.
NTSC_COLOR_MAP = dict(_BACKGROUND_SLOTS)
for _role, _codes in ROLE_NTSC.items():
    for _code, _index in zip(_codes, ROLE_RAMPS[_role]):
        if _code in NTSC_COLOR_MAP and NTSC_COLOR_MAP[_code] != _index:
            raise ValueError('Inconsistent ROM colour mapping for %02X' % _code)
        NTSC_COLOR_MAP[_code] = _index


def map_ntsc_color(code):
    if code in NTSC_COLOR_MAP:
        return NTSC_COLOR_MAP[code]
    return quantize_ramp((code,), _NTSC_RGB, _DAC_RGB)[0]


def rgb332_to_rgb888(value: int) -> Tuple[int, int, int]:
    r = (value >> 5) & 0x07
    g = (value >> 2) & 0x07
    b = value & 0x03
    return (round(r * 255 / 7), round(g * 255 / 7), round(b * 255 / 3))


def rgb332_to_uzebox(value: int) -> int:
    """Convert desktop RRRGGGBB to the hardware DAC's BBGGGRRR wiring."""
    return ((value >> 5) & 7) | (((value >> 2) & 7) << 3) | ((value & 3) << 6)


MODE13_PALETTE_RGB888: Tuple[Tuple[int, int, int], ...] = tuple(
    rgb332_to_rgb888(value) for value in MODE13_PALETTE_RGB332
)


def remap_source_pixel(source_index: int, role: str, *, transparent: int) -> int:
    if source_index == 0:
        return transparent
    ramp = ROLE_RAMPS[role]
    shade = source_index & 0x03
    if shade == 0:
        shade = 3
    return ramp[shade - 1]


def pack_standard_pair(first: int, second: int) -> int:
    """Pack pixel 0 in low nibble and pixel 1 in high nibble."""
    return ((second & 0x0F) << 4) | (first & 0x0F)


def pack_extended_pair(first: int, second: int) -> int:
    if first >= MODE13_COLOR_COUNT or second >= MODE13_COLOR_COUNT:
        raise ValueError(f"extended pair contains invalid colour: {first}, {second}")
    return STANDARD_TO_EXTENDED_TABLE[pack_standard_pair(first, second)]


def decode_extended_pair(encoded: int) -> Tuple[int, int]:
    standard = EXTENDED_TO_STANDARD_TABLE[encoded & 0xFF]
    return standard & 0x0F, (standard >> 4) & 0x0F


def build_palette_lut() -> Tuple[int, ...]:
    out = [MODE13_PALETTE_RGB332[0]] * 256
    for i, logical in enumerate(PALETTE_ENCODING_TABLE[:-1]):
        out[i] = MODE13_PALETTE_RGB332[logical]
    return tuple(out)


MODE13_EXTENDED_PALETTE_LUT = build_palette_lut()
