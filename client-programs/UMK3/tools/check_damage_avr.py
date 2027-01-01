"""Linked AVR half/quarter reducer, exact remainder and raw counter separation."""
import hashlib,json
from source_damage_freeze import damage_points
from check_cyrax_rules_avr import cpu,uze,sym,OUT,base,put
sym['mk_combo_damage']=sym['mk_load_bitmap']+9

cases=0
for p in (0,1):
 for shift in (0,1,2):
  for raw in range(256):
   for fraction in (0,1,82,83,164,165):
    for combo in (0,1):
     base(p,False);put('mk_damage_scale',p,shift);put('mk_psx_fraction',p,fraction);put('mk_combo_damage',p,20)
     cpu.r[24]=p;cpu.r[22]=raw;cpu.r[20]=combo
     cpu.run(sym['PsxApplyDamage'],-1)
     points=damage_points(raw,shift);scaled=points*100+fraction
     actual=(cpu.r[24],cpu.mem[sym['mk_psx_fraction']+p],cpu.mem[sym['mk_combo_damage']+p])
     expected=(scaled//166,scaled%166,(20+points*combo)&255)
     assert actual==expected,(p,shift,raw,fraction,combo,actual,expected)
     assert cpu.mem[sym['mk_damage_scale']+p]==shift,'reducer changed persistent object protection'
     cases+=1
report=dict(passed=True,uze_sha256=hashlib.sha256(uze).hexdigest(),damage_cases=cases,
 scope='Compiled reduction and conversion only; protection-setting reactions and combo callbacks require full emulator checks.')
(OUT/'damage-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
