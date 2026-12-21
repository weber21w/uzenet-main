#!/usr/bin/env python3
"""Generate row-interleaved 128-glyph 5x7 Flash font (896 bytes) for BL6 Thin-Client.

Layout in .font (placed at 0xFC00..0xFF7F, 3.5 x 256-byte aligned pages):
  Page 0 (0xFC00..0xFC7F): row 0 of glyphs 0..127
  Page 0 (0xFC80..0xFCFF): row 1 of glyphs 0..127
  Page 1 (0xFD00..0xFD7F): row 2 of glyphs 0..127
  Page 1 (0xFD80..0xFDFF): row 3 of glyphs 0..127
  Page 2 (0xFE00..0xFE7F): row 4 of glyphs 0..127
  Page 2 (0xFE80..0xFEFF): row 5 of glyphs 0..127
  Page 3 (0xFF00..0xFF7F): row 6 of glyphs 0..127
  Row 7 is rendered as an automatic 1px blank inter-line gap (FG = BG, 0 B Flash).

Each glyph byte encodes 5 horizontal pixels in bits 7..3 (bit 7 = leftmost pixel,
bit 3 = rightmost pixel; bit 2 = 0 for a crisp 1px inter-character gap).

Glyph indices:
  0..94   : Printable ASCII 0x20..0x7E (5x7 from assets/font-columns.txt)
  95..127 : 33 UI, box-drawing, progress-bar, arrow, and status glyphs
"""
import argparse
import pathlib
import re


def parse_ascii_glyphs(source: pathlib.Path):
    """Return 95 glyphs, each a 7-element list of row bytes (bits 7..3)."""
    lines = source.read_text().split('tileset_data:', 1)[1].splitlines()
    cols_list = []
    for line in lines:
        if line.strip().startswith('.byte'):
            cols_list.append([int(v, 16) for v in re.findall(r'0x([0-9A-Fa-f]{2})', line)])
    if len(cols_list) < 95 or any(len(g) != 5 for g in cols_list[:95]):
        raise ValueError('expected at least 95 five-column glyphs')
    glyphs = []
    for cols in cols_list[:95]:
        # Shift 7-row descender glyphs (those using bit 7) up by 1 row so all
        # 7 visible rows sit cleanly inside rows 0..6 without clipping.
        if any(c & 0x80 for c in cols):
            cols = [c >> 1 for c in cols]
        rows = []
        for r in range(7):
            # Matches upstream BL5: col[4] -> bit 7 (leftmost), col[0] -> bit 3.
            b = sum(((c >> r) & 1) << (idx + 3) for idx, c in enumerate(cols))
            rows.append(b)
        glyphs.append(rows)
    return glyphs


def _art(*lines):
    """Convert 7 lines of 5-char ASCII art ('#' = 1, '.' = 0) to 7 row bytes (bits 7..3)."""
    assert len(lines) == 7, f'expected 7 rows, got {len(lines)}'
    out = []
    for row in lines:
        assert len(row) == 5, f'expected 5 cols, got {len(row)}: {row!r}'
        val = 0
        for i, ch in enumerate(row):
            if ch == '#':
                val |= 1 << (7 - i)
        out.append(val)
    return out


# 33 UI / box-drawing / progress / icon glyphs (indices 95..127).
# Keep indices synchronized with BL6_GLYPH_* in custom-firmware/include/un_boot6_host.h.
UI_GLYPHS = [
    ('BOX_H', _art(
        '.....',
        '.....',
        '.....',
        '#####',
        '.....',
        '.....',
        '.....',
    )),
    ('BOX_V', _art(
        '..#..',
        '..#..',
        '..#..',
        '..#..',
        '..#..',
        '..#..',
        '..#..',
    )),
    ('BOX_TL', _art(
        '.....',
        '.....',
        '.....',
        '..###',
        '..#..',
        '..#..',
        '..#..',
    )),
    ('BOX_TR', _art(
        '.....',
        '.....',
        '.....',
        '###..',
        '..#..',
        '..#..',
        '..#..',
    )),
    ('BOX_BL', _art(
        '..#..',
        '..#..',
        '..#..',
        '..###',
        '.....',
        '.....',
        '.....',
    )),
    ('BOX_BR', _art(
        '..#..',
        '..#..',
        '..#..',
        '###..',
        '.....',
        '.....',
        '.....',
    )),
    ('BOX_LT', _art(
        '..#..',
        '..#..',
        '..#..',
        '..###',
        '..#..',
        '..#..',
        '..#..',
    )),
    ('BOX_RT', _art(
        '..#..',
        '..#..',
        '..#..',
        '###..',
        '..#..',
        '..#..',
        '..#..',
    )),
    ('BOX_TT', _art(
        '.....',
        '.....',
        '.....',
        '#####',
        '..#..',
        '..#..',
        '..#..',
    )),
    ('BOX_BT', _art(
        '..#..',
        '..#..',
        '..#..',
        '#####',
        '.....',
        '.....',
        '.....',
    )),
    ('BOX_X', _art(
        '..#..',
        '..#..',
        '..#..',
        '#####',
        '..#..',
        '..#..',
        '..#..',
    )),
    ('BOX_DH', _art(
        '.....',
        '.....',
        '#####',
        '.....',
        '#####',
        '.....',
        '.....',
    )),
    ('ARROW_R', _art(
        '.....',
        '.#...',
        '.##..',
        '.###.',
        '.##..',
        '.#...',
        '.....',
    )),
    ('ARROW_L', _art(
        '.....',
        '...#.',
        '..##.',
        '.###.',
        '..##.',
        '...#.',
        '.....',
    )),
    ('ARROW_U', _art(
        '.....',
        '..#..',
        '.###.',
        '#####',
        '.....',
        '.....',
        '.....',
    )),
    ('ARROW_D', _art(
        '.....',
        '.....',
        '#####',
        '.###.',
        '..#..',
        '.....',
        '.....',
    )),
    ('BLOCK_FULL', _art(
        '#####',
        '#####',
        '#####',
        '#####',
        '#####',
        '#####',
        '#####',
    )),
    ('PROG_FILL', _art(
        '.....',
        '#####',
        '#####',
        '#####',
        '#####',
        '#####',
        '.....',
    )),
    ('PROG_EMPTY', _art(
        '.....',
        '#####',
        '.....',
        '.#.#.',
        '.....',
        '#####',
        '.....',
    )),
    ('PROG_HALF', _art(
        '.....',
        '#####',
        '###..',
        '###.#',
        '###..',
        '#####',
        '.....',
    )),
    ('BLOCK_UP', _art(
        '#####',
        '#####',
        '#####',
        '#####',
        '.....',
        '.....',
        '.....',
    )),
    ('BLOCK_DN', _art(
        '.....',
        '.....',
        '.....',
        '#####',
        '#####',
        '#####',
        '#####',
    )),
    ('BULLET', _art(
        '.....',
        '.....',
        '..#..',
        '.###.',
        '..#..',
        '.....',
        '.....',
    )),
    ('CHECK', _art(
        '.....',
        '....#',
        '...##',
        '#.##.',
        '###..',
        '.#...',
        '.....',
    )),
    ('STAR', _art(
        '..#..',
        '..#..',
        '#####',
        '.###.',
        '.#.#.',
        '#...#',
        '.....',
    )),
    ('BOX_UNCHECK', _art(
        '.....',
        '#####',
        '#...#',
        '#...#',
        '#...#',
        '#####',
        '.....',
    )),
    ('BOX_CHECK', _art(
        '.....',
        '#####',
        '#..##',
        '##.##',
        '#####',
        '#####',
        '.....',
    )),
    ('FOLDER', _art(
        '.##..',
        '#####',
        '#...#',
        '#...#',
        '#...#',
        '#####',
        '.....',
    )),
    ('SD_ICON', _art(
        '.####',
        '#####',
        '#.#.#',
        '#####',
        '#####',
        '#####',
        '.....',
    )),
    ('WIFI_1', _art(
        '.....',
        '.....',
        '.....',
        '.....',
        '.....',
        '#....',
        '#....',
    )),
    ('WIFI_2', _art(
        '.....',
        '.....',
        '.....',
        '..#..',
        '..#..',
        '#.#..',
        '#.#..',
    )),
    ('WIFI_3', _art(
        '.....',
        '....#',
        '....#',
        '..#.#',
        '..#.#',
        '#.#.#',
        '#.#.#',
    )),
    ('CURSOR', _art(
        '#....',
        '##...',
        '###..',
        '####.',
        '#####',
        '###..',
        '#..#.',
    )),
]


def build_font_table(source: pathlib.Path) -> bytes:
    glyphs = parse_ascii_glyphs(source)
    assert len(UI_GLYPHS) == 33
    for _name, rows in UI_GLYPHS:
        glyphs.append(rows)
    assert len(glyphs) == 128

    # Row-interleaved: rows 0..6 (7 x 128 = 896 bytes).
    out = bytearray(896)
    for row in range(7):
        base = row * 128
        for idx in range(128):
            out[base + idx] = glyphs[idx][row]
    return bytes(out)


def render_asm(table: bytes) -> str:
    assert len(table) == 896
    lines = [
        '/* Auto-generated by tools/gen_flash_font.py - DO NOT EDIT BY HAND. */',
        '/* 128 glyphs x 7 rows = 896 bytes, row-interleaved across 0xFC00..0xFF7F. */',
        '/* Row 7 is rendered as a 1px inter-line gap (FG = BG) with 0 B Flash cost. */',
        '',
        '.section .font,"a",@progbits',
        '.global flash_font_128',
        'flash_font_128:',
    ]
    for row in range(7):
        lines.append(f'/* Row {row} (page {row // 2}, half {row & 1}) */')
        base = row * 128
        for off in range(0, 128, 16):
            chunk = ', '.join(f'0x{b:02X}' for b in table[base + off:base + off + 16])
            lines.append(f'\t.byte {chunk}')
    lines.append('')
    return '\n'.join(lines)


def main():
    root = pathlib.Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=pathlib.Path, default=root / 'assets' / 'font-columns.txt')
    parser.add_argument('--output', type=pathlib.Path, default=root / 'flash_font_128.s')
    args = parser.parse_args()
    table = build_font_table(args.source)
    args.output.write_text(render_asm(table))
    print(f'Generated {args.output} ({len(table)} bytes, 128 glyphs x 7 rows)')


if __name__ == '__main__':
    main()
