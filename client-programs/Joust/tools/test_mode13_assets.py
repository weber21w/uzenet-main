#!/usr/bin/env python3
"""Validate Joust's generated Mode 13 palette and tile-bank encodings."""
from __future__ import annotations

import argparse
from pathlib import Path
from typing import Iterable, Set

from emit_uzebox_assets_from_png import (
    AssetBanks,
    BANK_ACTORS,
    BANK_BG,
    BANK_HUD,
    BANK_LARGE_EFFECTS,
    BANK_RIDERS_EGGS,
    load_manifest,
    populate_from_ripped_png,
)
from mode13_palette import (
    EXTENDED_TO_STANDARD_TABLE,
    MODE13_COLOR_COUNT,
    MODE13_TRANSPARENT_SPRITE,
    PALETTE_ENCODING_TABLE,
    decode_extended_pair,
    pack_extended_pair,
)


def standard_nibbles(data: Iterable[int]) -> Iterable[int]:
    for value in data:
        yield value & 0x0F
        yield (value >> 4) & 0x0F


def validate(args: argparse.Namespace) -> int:
    pair_set = set(zip(PALETTE_ENCODING_TABLE[:-1], PALETTE_ENCODING_TABLE[1:]))
    expected_pair_count = MODE13_COLOR_COUNT * MODE13_COLOR_COUNT
    if len(pair_set) != expected_pair_count:
        raise AssertionError(f"extended sequence covers {len(pair_set)} pairs, expected {expected_pair_count}")

    for first in range(MODE13_COLOR_COUNT):
        for second in range(MODE13_COLOR_COUNT):
            encoded = pack_extended_pair(first, second)
            decoded = decode_extended_pair(encoded)
            if decoded != (first, second):
                raise AssertionError(f"extended round trip failed for {(first, second)}: {encoded:#04x} -> {decoded}")

    # A known 15-colour extended-palette pair from the official sequence.
    if pack_extended_pair(6, 3) != 0xA4:
        raise AssertionError("Mode 13 pair (6,3) must encode as 0xA4")

    sheets, refs, _manifest = load_manifest(args.assets)
    if not sheets or not refs:
        raise AssertionError(f"no ripped PNG assets found under {args.assets}")
    banks = AssetBanks()
    copied = populate_from_ripped_png(banks, sheets, refs)
    if copied < 70:
        raise AssertionError(f"only {copied} ripped frames copied; expected at least 70")

    # Background flames only affect black scenery; black source ink is a no-op.
    for tile in banks.data[BANK_HUD][1:29]:
        if 0 in set(standard_nibbles(tile)):
            raise AssertionError("flame coverage includes invisible black source pixels")

    # The game stores byte offsets 0,2,4,6, rather than frame indices 0..3.
    expected_troll = AssetBanks()
    for offset in (0, 2, 4, 6):
        expected_troll.put_frame(sheets, refs, "troll_frames", f"troll_{offset:02X}",
                                BANK_LARGE_EFFECTS, 0, 2, 2, role="troll")
        first = 0x50 + (offset // 2) * 4
        if banks.data[BANK_LARGE_EFFECTS][first:first+4] != expected_troll.data[BANK_LARGE_EFFECTS][:4]:
            raise AssertionError(f"troll byte offset {offset} selects the wrong ROM frame")

    if any(banks.data[BANK_BG][0]):
        raise AssertionError("background tile zero must remain all-black")
    if any(banks.data[BANK_BG][5]) or any(banks.data[BANK_BG][6]):
        raise AssertionError("generic HUD/message semantic tiles must remain black; live glyphs use the 0x20+ range")
    if not any(banks.data[BANK_BG][1]):
        raise AssertionError("platform tile must contain visible pixels")
    if not any(banks.data[BANK_BG][0x21]):
        raise AssertionError("HUD glyph tile for character code 1 must contain visible pixels")

    bg_colors: Set[int] = set()
    for tile in banks.data[BANK_BG]:
        for encoded in tile:
            standard = EXTENDED_TO_STANDARD_TABLE[encoded]
            first = standard & 0x0F
            second = (standard >> 4) & 0x0F
            if first >= MODE13_COLOR_COUNT or second >= MODE13_COLOR_COUNT:
                raise AssertionError(f"background contains invalid logical pair {(first, second)}")
            bg_colors.update((first, second))

    sprite_banks = (BANK_ACTORS, BANK_RIDERS_EGGS, BANK_LARGE_EFFECTS, BANK_HUD)
    sprite_colors: Set[int] = set()
    transparent_count = 0
    for bank in sprite_banks:
        for tile in banks.data[bank]:
            for color in standard_nibbles(tile):
                if color == MODE13_TRANSPARENT_SPRITE:
                    transparent_count += 1
                elif color >= MODE13_COLOR_COUNT:
                    raise AssertionError(f"sprite bank {bank} contains invalid colour {color}")
                else:
                    sprite_colors.add(color)
    if transparent_count == 0:
        raise AssertionError("sprite banks contain no 0xF transparent pixels")

    if set(standard_nibbles(banks.data[BANK_ACTORS][0x00])) != {MODE13_TRANSPARENT_SPRITE}:
        raise AssertionError("unmapped actor tiles must remain transparent")
    if set(standard_nibbles(banks.data[BANK_HUD][0x00])) != {MODE13_TRANSPARENT_SPRITE}:
        raise AssertionError("unmapped HUD tiles must remain transparent")

    popup_frames = []
    for variant in range(6):
        left = bytes(banks.data[BANK_HUD][0x20 + variant * 2])
        right = bytes(banks.data[BANK_HUD][0x21 + variant * 2])
        visible = sum(1 for color in standard_nibbles(left + right) if color != MODE13_TRANSPARENT_SPRITE)
        if visible < 10:
            raise AssertionError(f"score popup variant {variant} is too sparse: {visible} pixels")
        popup_frames.append(left + right)
    if len(set(popup_frames)) < 5:
        raise AssertionError("score popup bank must contain at least five distinct values")

    # Text must have one white ink. Popups must contain precisely the numeral
    # mask, so an accidental white-on-white shadow cannot pass a colour check.
    for code in range(0x40):
        colors={c for v in banks.data[BANK_BG][0x20+code] for c in decode_extended_pair(v)}
        if not colors <= {0,12}:raise AssertionError(('non-white glyph',code,colors))
    from emit_uzebox_assets_from_png import SCORE_POPUP_TEXT,SCORE_DIGIT_3X5
    for variant,text in enumerate(SCORE_POPUP_TEXT):
        expected={(max(0,(16-(len(text)*4-1))//2)+i*4+x,1+y)
                  for i,ch in enumerate(text) for y,row in enumerate(SCORE_DIGIT_3X5[ch])
                  for x,bit in enumerate(row) if bit=='1'}
        actual=set()
        for half in range(2):
            pixels=list(standard_nibbles(banks.data[BANK_HUD][0x20+variant*2+half]))
            for n,color in enumerate(pixels):
                if color!=MODE13_TRANSPARENT_SPRITE:
                    assert color==12,('non-white popup',variant,color)
                    actual.add((half*8+n%8,n//8))
        if actual!=expected:raise AssertionError(('popup has shadow/missing numeral pixels',variant,actual^expected))

    # Independently decode each of the original directional pterry frames.
    # Checking against a flipped/centred PNG would conceal the original bug.
    from mode13_palette import ROLE_RAMPS
    rom=(Path(__file__).resolve().parents[1]/'assets/Joust (USA).bin').read_bytes()
    for direction,lo,base in (('right',0x44,0x20),('left',0x2c,0x38)):
        for frame in range(6):
            ramp=ROLE_RAMPS['pterry' if frame<3 else 'pterry_alt']
            for y in range(16):
                for x in range(16):
                    value=rom[((0xaf-y)<<8)+lo+frame*4+x//4-0x8000]
                    ink=(value>>(6-2*(x&3)))&3
                    expected=ramp[ink-1] if ink else MODE13_TRANSPARENT_SPRITE
                    tile=banks.data[BANK_LARGE_EFFECTS][base+frame*4+(y//8)*2+x//8]
                    pair=tile[(y%8)*4+(x%8)//2];actual=(pair>>(4*(x&1)))&15
                    if actual!=expected:raise AssertionError(('pterry differs from ROM',direction,frame,x,y,actual,expected))

    p0_colors = set(standard_nibbles(banks.data[BANK_ACTORS][0x20])) - {MODE13_TRANSPARENT_SPRITE}
    p1_colors = set(standard_nibbles(banks.data[BANK_ACTORS][0x40])) - {MODE13_TRANSPARENT_SPRITE}
    if not p0_colors or not p1_colors or p0_colors == p1_colors:
        raise AssertionError(f"player colour families are not distinct: p0={p0_colors}, p1={p1_colors}")
    if p0_colors != {1,2,6} or p1_colors != {3,4,12}:
        raise AssertionError(f"normal players must retain all three ROM colors: p0={p0_colors}, p1={p1_colors}")
    from mode13_palette import ROLE_RAMPS
    if len(set(ROLE_RAMPS['bounder']))!=3:
        raise AssertionError('Enemy bird light/body/shadow colors collapsed')
    from mode13_palette import ROLE_NTSC, MODE13_PALETTE_RGB888, _NTSC_RGB, map_ntsc_color
    from mode13_palette import BACKGROUND_DAC, MODE13_PALETTE_RGB332, rgb332_to_rgb888
    from joust_color_quantizer import quantize_ramp, oklab, distance
    hardware = [rgb332_to_rgb888(v) for v in range(256)]
    for code,expected in BACKGROUND_DAC.items():
        nearest = min(range(256),key=lambda v:distance(_NTSC_RGB[code],hardware[v]))
        if expected != nearest or MODE13_PALETTE_RGB332[map_ntsc_color(code)] != nearest:
            raise AssertionError(f'Background ink {code:02X} does not use its nearest DAC colour')
    import joust_rom_graphics as scenery
    original_map = scenery.atari_color
    try:
        scenery.atari_color = lambda code:code
        original = scenery.paint(scenery.blank(),range(33))
    finally:
        scenery.atari_color = original_map
    inks = {c for row in original for c in row if c is not None}|{0}
    if len(inks)!=6 or len({map_ntsc_color(c) for c in inks})!=6:
        raise AssertionError('Static ROM background lost a unique colour')
    inks.add(0x29)
    if len({map_ntsc_color(c) for c in inks})!=7:
        raise AssertionError('Background plus animated lava lost a unique colour')
    for role,codes in ROLE_NTSC.items():
        ramp = ROLE_RAMPS[role]
        for i,code in enumerate(codes):
            if map_ntsc_color(code) != ramp[i]:
                raise AssertionError(f'Scenery/sprite ROM ink mismatch in {role}')
            for j in range(i):
                a,b = oklab(_NTSC_RGB[code]),oklab(_NTSC_RGB[codes[j]])
                x,y = oklab(MODE13_PALETTE_RGB888[ramp[i]]),oklab(MODE13_PALETTE_RGB888[ramp[j]])
                if distance(a,b) > .035**2 and ramp[i] == ramp[j]:
                    raise AssertionError(f'Collapsed ROM inks in {role}')
                if abs(a[0]-b[0]) > .035 and (a[0]-b[0])*(x[0]-y[0]) <= 0:
                    raise AssertionError(f'Reversed light/dark inks in {role}')
    # Regression: an independently rounded enemy ramp lost its dark shade
    # before a dedicated olive slot was allocated. Joint assignment must keep
    # all three inks even with that older, less suitable palette.
    limited = list(MODE13_PALETTE_RGB888)
    limited[8] = (146,36,0)
    codes = ROLE_NTSC['bounder']
    nearest = tuple(min(range(15),key=lambda i:distance(_NTSC_RGB[c],limited[i])) for c in codes)
    if len(set(nearest)) != 2 or len(set(quantize_ramp(codes,_NTSC_RGB,limited))) != 3:
        raise AssertionError('Contrast-aware quantizer failed collapsed-ramp regression')
    egg=list(standard_nibbles(banks.data[BANK_RIDERS_EGGS][0x40]))
    shape=(".##.","####","####","####",".##.","....","....","....")
    for y in range(8):
        for x in range(8):
            opaque=x<4 and shape[y][x]=='#'
            if (egg[y*8+x]!=MODE13_TRANSPARENT_SPRITE)!=opaque:
                raise AssertionError(f"egg MARIA origin/visible bottom moved at {x},{y}")

    rider_colors = set(standard_nibbles(banks.data[BANK_RIDERS_EGGS][0x20])) - {MODE13_TRANSPARENT_SPRITE}
    if not ({3, 13} <= rider_colors):
        raise AssertionError(f"ROM rider must retain its yellow helmet and green lance: {rider_colors}")
    rider_visible_pixels = sum(1 for color in standard_nibbles(banks.data[BANK_RIDERS_EGGS][0x20]) if color != MODE13_TRANSPARENT_SPRITE)
    if rider_visible_pixels < 12:
        raise AssertionError(f"ROM mounted rider is too sparse: {rider_visible_pixels} pixels")

    print("Mode 13 asset validation passed")
    print(f"  copied ripped frames: {copied}")
    print(f"  background logical colours: {sorted(bg_colors)}")
    print(f"  sprite logical colours: {sorted(sprite_colors)}")
    print(f"  sprite transparent nibbles: {transparent_count}")
    print(f"  player 0 first-cell colours: {sorted(p0_colors)}")
    print(f"  player 1 first-cell colours: {sorted(p1_colors)}")
    print(f"  player rider colours: {sorted(rider_colors)}")
    print(f"  player rider visible pixels: {rider_visible_pixels}")
    print(f"  score popup variants: {len(popup_frames)} ({len(set(popup_frames))} distinct images)")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--assets", type=Path, default=Path("assets_png"))
    return validate(parser.parse_args())


if __name__ == "__main__":
    raise SystemExit(main())
