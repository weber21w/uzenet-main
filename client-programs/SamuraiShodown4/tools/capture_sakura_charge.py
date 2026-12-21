"""Capture Hadouken charge tap variants without issuing a second move."""
import json,subprocess
from capture_final_specials import R,plan
from capture_next_specials import P
from next_special_data import load,special_rows
out=R/'build/reference-timing/sakura-charge-details';out.mkdir(exist_ok=True)
cases=[]
for taps in (0,1,2,3,4,6,10):
 for strength in range(3):
  c=next(c for c in plan('sakura') if c['profile']==30+strength)
  c=dict(c,name=f'charge-{taps}',inputs=dict(c['inputs']))
  for n in range(taps):
   for t in range(142+n*6,145+n*6):c['inputs'][t]=P[strength]
  cases.append(c)
(out/'plan.json').write_text(json.dumps(cases,indent=2))
p=out/'inputs.txt';p.write_text(' '.join(str(c['inputs'].get(t,0)) for c in cases for t in range(720)))
with (out/'capture.log').open('w') as log:
 subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+720*len(cases)),'2400','13','0','--sagat','14',str(p),'999'],cwd=R,stdout=log,stderr=subprocess.STDOUT,check=True)
for c in load(out):
 s=special_rows(c);states=[]
 for i,r in enumerate(s):
  if not states or states[-1][1]!=r['a'][7]:states.append((i,r['a'][7]))
 print(c['name'],c['strength'],len(s),states)
