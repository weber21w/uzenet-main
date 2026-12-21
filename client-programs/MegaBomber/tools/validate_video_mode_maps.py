#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=(ROOT/'kernel'/'videoMode3'/'videoMode3.c').read_text()
for n in range(29):
    assert f'MAP == {n}' in p, f'Mode 3 missing MAP {n} selector'
    assert f'map{n}/tileoffsets.inc' in p, f'Mode 3 missing MAP {n} tile offsets'
    t=(ROOT/'data'/'graphics'/f'map{n}'/'tileoffsets.inc').read_text()
    for name in ('SPECIAL_FOREGROUND_START','SPECIAL_FOREGROUND_END','SPECIAL_OCCLUSION_START','SPECIAL_OCCLUSION_END'):
        assert f'#define {name}' in t, f'MAP {n} missing {name}'
assert 'valid: 0..28' in p

assert 'map5/sandman_defs.inc' in p, 'Mode 3 MAP5 must include Sand Man generated constants before tile offsets'
assert 'map6/seesaw_defs.inc' in p, 'Mode 3 MAP6 must include SeeSaw generated constants before tile offsets'
assert 'map10/seesaw_defs.inc' in p, 'Mode 3 MAP10 must include SeeSaw generated constants before tile offsets'
assert p.index('map5/sandman_defs.inc') < p.index('map5/tileoffsets.inc')
assert p.index('map6/seesaw_defs.inc') < p.index('map6/tileoffsets.inc')
assert p.index('map10/seesaw_defs.inc') < p.index('map10/tileoffsets.inc')
print('PASS: bundled Mode 3 renderer supports MAP0..MAP28 and every map defines foreground/occlusion ranges')

vm=(ROOT/'kernel'/'videoMode3'/'videoMode3.c').read_text()
assert '#if SPECIAL_OCCLUSION_START != 255' in vm
assert '#if SPECIAL_FOREGROUND_START != 255' not in vm
print('PASS: opaque occlusion is independent of foreground-mask availability')
