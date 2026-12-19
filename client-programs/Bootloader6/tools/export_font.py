#!/usr/bin/env python3
"""Export two SD sectors of RAM-ready printable ASCII font and theme data.

760 glyph bytes, 16 foreground colors, 16 background colors, 192 packed
scanline indices (foreground high nibble), and 40 reserved zero bytes.
"""
import argparse
import pathlib
import re


def default_theme():
    # Exact Graphics_paldata from upstream Bootloader5/graphics.s (Jubatian).
    # Keep all entries, including the original selection-bar gradient colors.
    foreground = bytes.fromhex('FF FF 00 00 00 00 00 00 AD B6 B7 FF FF B7 B6 AD')
    background = bytes.fromhex('00 66 00 00 00 00 00 00 01 0A 0B 13 13 0B 0A 01')
    lines = bytearray(192)  # BL5's normal white text on black.
    # Fit BL5's static copper panels and bright borders to our one-row header
    # and icon/details area. The selected row uses foreground/background 1.
    lines[:7] = bytes([0x0A]) * 7
    lines[7] = 0x01
    lines[143] = 0x01
    lines[144:] = bytes([0x0A]) * 48
    return foreground + background + lines


def export(source):
    lines = source.read_text().split('tileset_data:', 1)[1].splitlines()
    glyphs = []
    for line in lines:
        if line.strip().startswith('.byte'):
            glyphs.append([int(value, 16) for value in re.findall(r'0x([0-9A-Fa-f]{2})', line)])
    if len(glyphs) < 95 or any(len(glyph) != 5 for glyph in glyphs[:95]):
        raise ValueError('expected at least 95 five-column glyphs')
    output = bytearray()
    for glyph in glyphs[:95]:
        for row in range(8):
            # Match upstream BL5's repeated ROR into a zeroed RAM tile.
            output.append(sum(((column >> row) & 1) << (index + 3) for index, column in enumerate(glyph)))
    output.extend(default_theme())
    return bytes(output).ljust(1024, b"\x00")


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    root = pathlib.Path(__file__).resolve().parent.parent
    parser.add_argument('--source', type=pathlib.Path, default=root / 'assets' / 'font-columns.txt')
    parser.add_argument('--output', type=pathlib.Path, default=root / 'assets' / 'UZENET.FNT')
    args = parser.parse_args()
    data = export(args.source)
    assert len(data) == 1024
    args.output.write_bytes(data)
    print(f'Wrote {len(data)} RAM-ready font bytes to {args.output}')
