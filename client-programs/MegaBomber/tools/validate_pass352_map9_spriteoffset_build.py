#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
vm=(R/'kernel/videoMode3/videoMode3.c').read_text()
assert '#if MAP == 2 || MAP == 9 || MAP == 27\n    #include "../data/graphics/spriteoffsets.inc"' in vm
assert '#if MAP != 9\n\t\tunsigned char tile=0;' in vm
assert 'sprites[i].tileIndex>=FIRSTBOMBSPRITE' in vm
assert 'sprites[i].tileIndex<FIRSTSPECIALSPRITE' in vm
print('PASS: MAP9 Mode3 imports shared bomb sprite offsets and omits dead generic tile bookkeeping')
