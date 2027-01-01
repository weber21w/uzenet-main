"""Linked reaction setters distinguish half/quarter and retain stronger protection."""
import hashlib,json
from check_height_selection_avr import cpu,uze,sym,OUT,meta,prepare,run,put
cases=[]
for f in meta:
 for p in (0,1):
  for before in (0,1,2):
   for kind in (37,42,43,44,45,46):
    prepare(f,p,0,100);put('mk_damage_scale',p,before)
    for q in (0,1):put('mk_x',q,80+80*q,2)
    run('PsxReactionStart',p,kind)
    wanted=max(before,2 if kind==45 and f['engine_slot']!=5 else 1)
    actual=cpu.mem[sym['mk_damage_scale']+p]
    assert actual==wanted,('reaction protection',f['engine_slot'],p,kind,before,actual,wanted)
    cases.append(dict(fighter=f['engine_slot'],player=p,kind=kind,before=before,after=actual))
report=dict(passed=True,uze_sha256=hashlib.sha256(uze).hexdigest(),cases=cases,
 scope='Compiled named protection setters; C r_combo5 has its explicit Liu victim exception. Supplied MK3 cannot verify UMK3-only callback changes.')
(OUT/'protection-reactions-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(dict(passed=True,protection_cases=len(cases),uze_sha256=report['uze_sha256']))
