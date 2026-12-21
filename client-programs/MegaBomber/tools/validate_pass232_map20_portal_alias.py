#!/usr/bin/env python3
from pathlib import Path
import re
r=Path(__file__).resolve().parents[1]
ps=(r/'data/graphics/map20/packed_specialsprites.inc').read_text()
st=(r/'data/graphics/map20/specialtiles.inc').read_text()
vm=(r/'kernel/videoMode3/videoMode3.c').read_text()
lo=(r/'logic.h').read_text()
def bytes_of(text): return [int(x,16) for x in re.findall(r'0x([0-9A-Fa-f]{2})',text)]
pb=bytes_of(ps); tb=bytes_of(st)
assert len(pb)==12*32, f'expected 9 cart + 3 debris packed tiles, got {len(pb)//32}'
assert len(tb)==40*64, f'expected 3 portal frames + rails + stopped cart, got {len(tb)//64}'
assert 'packed 4bpp' in ps
assert '(MYSTERY_PORTAL0+portalTile)' in vm and 'pgm_read_byte(p)' in vm
assert 'MYSTERY_PORTAL_RAM_BASE' not in vm and 'MYSTERY_PORTAL_RAM_BASE' not in lo
assert 'ram_tiles_limit=RAM_TILES_COUNT' in lo
print('PASS pass232/current: MAP20 portal overlay aliases flash MapTiles and reserves no portal ram_tiles')
