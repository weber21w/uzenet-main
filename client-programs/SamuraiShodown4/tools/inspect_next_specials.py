import csv,json,sys,struct
from collections import Counter
from pathlib import Path
R=Path(__file__).resolve().parents[1]
for name in sys.argv[1:] or ('birdie','akuma','zangief'):
 for variant in ('far','near'):
  d=R/f'build/reference-timing/{name}-specials-{variant}'
  if not (d/'compact-steps.bin').exists():continue
  plan=json.loads((d/'plan.json').read_text());groups=[[] for _ in plan]
  raw=(d/'compact-steps.bin').read_bytes()
  for n in range(0,len(raw)-561,562):
   t=struct.unpack_from('<I',raw,n)[0];i=(t-2400)//720
   if 0<=i<len(groups):groups[i].append(raw[n+4:n+260])
  print(name,variant)
  for c,rows in zip(plan,groups):
   if not rows:continue
   attack=[b for b in rows if b[5]==4 or b[6] in (14,16)]
   print(c['profile'],c['name'],len(attack),dict(Counter((b[5],b[6],b[7]) for b in attack)),sorted(set(b[33] for b in attack)))
