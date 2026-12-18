"""Validated native 16.16 velocities scaled horizontally by one half to Q4."""
import json,struct
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/actors';F=json.loads((O/'assets.json').read_text())['fighters'];rows=[]
for f,name in enumerate(F):
 shot=[60,45,82,64,45,40,60][f];release=[26,23,27,12,23,18,12][f]
 rush=[52,60,64,60,68,60,0][f];first=[3,13,8,11,0,0,0][f];end=[27,42,32,45,43,24,32][f]
 if f!=3:
  d=json.loads((O/f'dynamics-{name}-far.json').read_text())['shot'];t=d['final_input']+release;b=(R/f'build/dynamics-{name}-shot-far/{t:03}.wram').read_bytes();native=struct.unpack_from('<H',b,0xcd40)[0]+struct.unpack_from('<H',b,0xcd42)[0]/65536;assert native*8==shot,(name,native,shot)
 rows.append([shot,release,[8,7,4,10,7,3,7][f],rush,first,end])
freeze=json.loads((O/'dynamics-sub-zero.json').read_text())['shot']['trace'];hit=next(i for i,r in enumerate(freeze) if r[2]!=0xb7ac);ready=next(i for i in range(hit+1,len(freeze)) if freeze[i][2]==0xb7ac);assert ready-hit==202
spear=json.loads((O/'dynamics-scorpion.json').read_text())['shot']['trace'];assert spear[49][2]==0xb770 and spear[185][2]==0xb7ac
(O/'dynamics_assets.h').write_text('static const u8 mk_special_motion[7][6] PROGMEM={'+','.join('{'+','.join(map(str,r))+'}' for r in rows)+'};\n#define MK_FREEZE_FIELDS 202\n#define MK_SPEAR_HOLD 39\n#define MK_SPEAR_RECOVER 78\n')
(O/'dynamics-reference.json').write_text(json.dumps(dict(rows=rows,freeze_fields=202,spear_hold=39,spear_pull_source_speed=6,spear_recovery_after_arrival=78,source='Native ROM one-field captures; projectile velocity CD40/CD42, actor velocity CB40/CB42; throw victim roots and health',remaining=['Sub-Zero slide and Sonya ring commands not yet recovered','Bonus matches use fall-pose victims; original-roster victim phases are aligned from separate captures','Travel uses a repeated 10/11 cadence, collision-dependent timing remains approximate']),indent=2))
print(rows)
