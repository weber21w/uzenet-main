"""Convert the local Arduboy font into BL6 rows; keep all printable ASCII.

Classic BL5 uses the existing default_theme. Terminal uses the kernel's
Arduboy 5x7 font. Bold thickens Terminal to the right within five columns,
retaining the sixth column as inter-character space. See assets/FONTS.txt.
"""
import sys
from pathlib import Path
import re

root = Path(__file__).resolve().parent
source = Path(sys.argv[1]) if len(sys.argv) > 1 else root / '../../UNTool/build/uzebox/kernel/videoMode22/arduboy_font5x7.inc'
columns = bytes(int(x, 16) for x in re.findall(r'0x([0-9A-Fa-f]{2})', source.read_text()))
assert len(columns) >= 127 * 5
terminal = bytes(sum(((columns[code * 5 + x] >> y) & 1) << (7 - x)
                     for x in range(5))
                 for code in range(32, 127) for y in range(8))
bold = bytes(row | ((row >> 1) & 0xF8) for row in terminal)
classic = (root / '../assets/UZENET.FNT').read_bytes()[:760]
assert len(terminal) == len(bold) == len(classic) == 760
assert len({classic, terminal, bold}) == 3
for font in (classic, terminal, bold):
    assert font[:8] == bytes(8), 'space must remain blank'
    assert all(not row & 7 for row in font), 'keep the sixth column clear'
    for code in range(33, 127):
        assert any(font[(code - 32) * 8:(code - 31) * 8]), f'missing {chr(code)!r}'
    for code in range(ord('A'), ord('Z') + 1):
        assert font[(code-32)*8:(code-31)*8] != font[code*8:(code+1)*8], 'keep lowercase'
(root / 'build/fonts.bin').write_bytes(terminal + bold)
print('Fonts: Classic BL5, Terminal, Bold; 95 glyphs each, 6x8 cells')
