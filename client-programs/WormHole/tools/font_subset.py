#!/usr/bin/env python3
"""Keep the TV utility's glyphs in flash; original font is the SID demo font."""
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
s=(root/'assets/font.inc').read_text().split('PROGMEM={',1)[1]
s=re.sub(r'//[^\n]*','',s)
pixels=[int(x,16) for x in re.findall(r'0x[0-9a-fA-F]+',s)]
chars=' -./0123456789:?ABCDEFGHIJKLMNOPQRSTUVWXYZ_'
assert len(pixels)==4096
rows=['/* Subset of the checkout SID demo GPL 8x8 font. */',
      'static const char font_chars[] PROGMEM="'+chars+'";',
      'static const unsigned char font[] PROGMEM={']
for c in chars:
 rows.append('/* '+c+' */ '+','.join('0x%02x'%p for p in pixels[(ord(c)-32)*64:(ord(c)-31)*64])+',')
rows.append('};\n')
(root/'assets/font_small.inc').write_text('\n'.join(rows))
