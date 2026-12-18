"""Validate native projectile block trials and export fractional chip rules."""
import json
from pathlib import Path
from capture_reference import EXPECTED
from capture_mechanics import FIGHTERS
O=Path(__file__).resolve().parents[1]/'build/actors'
r=json.loads((O/'shot-block-reference.json').read_text());assert r['source_sha256']==EXPECTED
damage=[]
for name in FIGHTERS:
 cases=[c for c in r['cases'] if c['fighter']==name];assert len(cases)==6
 full=[c for c in cases if c['initial_health']==120];values={c['damage'] for c in full};assert len(values)==1
 value=values.pop();assert {c['phase'] for c in full}=={0,1,2}
 assert all(c['damage']==min(value,c['initial_health']) for c in cases)
 assert all(any(t['shot_vx'] for t in c['trace']) for c in cases)
 damage.append(value)
(O/'shot_block_reference.h').write_text('/* Native standing-block chip, health units out of 120. */\nstatic const u8 mk_shot_chip[7] PROGMEM={'+','.join(map(str,damage))+'};\n')
print(damage)
