"""Known 7800 notes and fallback oscillator invariants, independent fixtures."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from native_synth_codegen import recipes
rows=recipes()
assert len(rows)==19 and sum(map(len,rows))==352
# Coin: AUDF $0b/$0b, AUDV $04/$00, AUDC $04/$04.
assert rows[0][:2]==[(22,12),(22,0)]
# Footstep: AUDF $04, AUDV $88 hold, AUDC $86 hold (divide-31 tone).
assert rows[6]==[(2,24)]
# Skid's original repeating pitch contour uses constant AUDV $88/AUDC $84.
assert len(rows[15])==32 and rows[15][0]==(13,24)
assert all(shape==24 for _,shape in rows[15])
assert rows[18][0][1]&128  # Flap uses AUDC $88 noise.
assert all(0<=inc<=127 and (shape&63)<=45 for row in rows for inc,shape in row)
for seed in (0x5d,0xa7):
    state=seed;seen=set()
    while state not in seen:
        assert state;seen.add(state);state=(state>>1)^(0xb8 if state&1 else 0)
    assert state==seed and len(seen)==255
print('19 recipes, known notes/holds, 352 steps, amplitude bounds and 255-state noise passed')
