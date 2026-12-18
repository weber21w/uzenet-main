"""Export the measured native skull knockback, scaled vertically by 4/7."""
import json
from pathlib import Path
from capture_reference import EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
r=json.loads((O/'skull-contact-reference.json').read_text())
assert r['rom_sha256']==EXPECTED
miss=next(c for c in r['cases'] if c['gap']==200 and c['mode']=='miss')['trace']
# The active P1 slot travels, then is reset in place at the next release.
assert miss[24][3][1][0:5]==[3,0,0,535,0]
assert miss[64][3][1][0:5]==[4,65528,8192,377,32768]
assert miss[65][3][1][0:5]==[3,0,0,535,0]
assert all(v[3][0][0]==0 for v in miss)
case=next(c for c in r['cases'] if c['gap']==140 and c['mode']=='hit')
t=case['health_changes'][0][0];trace=case['trace']
assert trace[t-1][0]-min(v[0] for v in trace)==24
flight=trace[t+1:t+35]
assert len(flight)==34
heights=[max(0,(104*65536-(v[6]*65536+v[13]))*4//(7*65536)) for v in flight]
roots=[v[9]*65536+v[10] for v in flight]
assert all(roots[i]-roots[i-1]==-98304 for i in range(1,34))
assert max(heights)==29 and heights[-1]==0
(O/'skull_reference.h').write_text('#pragma once\n/* Native 24/120 damage; -1.5 source pixels/field, 34 flight fields. */\nstatic const u8 mk_skull_flight[34] PROGMEM={'+','.join(map(str,heights))+'};\n')
print(heights)

