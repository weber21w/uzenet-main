"""Capture Patriot Circle parts two and three independently at each strength."""
import json,subprocess
from capture_final_specials import R,plan
from capture_next_specials import P,D,F
out=R/'build/reference-timing/rolento-patriot-chain';out.mkdir(exist_ok=True)
cases=[]
for part in (2,3):
 for strength in range(3):
  c=next(c for c in plan('rolento') if c['profile']==30+strength)
  c=dict(c,name=f'patriot-{part}',profile=87+(part-2)*3+strength,continuation_state=part*2,inputs=dict(c['inputs']))
  for t in ((145,) if part==2 else (145,181)):
   for n,d in enumerate((D,D|F,F)):
    for j in range(3):c['inputs'][t+n*3+j]=d|(P[strength] if n==2 else 0)
  cases.append(c)
(out/'plan.json').write_text(json.dumps(cases,indent=2))
p=out/'inputs.txt';p.write_text(' '.join(str(c['inputs'].get(t,0)) for c in cases for t in range(720)))
with (out/'capture.log').open('w') as log:
 subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+720*len(cases)),'2400','14','0','--sagat','14',str(p),'999'],cwd=R,stdout=log,stderr=subprocess.STDOUT,check=True)
from next_special_data import load,special_rows
for c in load(out):
 seq=special_rows(c);states=[]
 for i,r in enumerate(seq):
  if not states or r['a'][7]!=states[-1][1]:states.append((i,r['a'][7]))
 print(c['name'],c['strength'],len(seq),states)
 assert c['continuation_state'] in [s for _,s in states]
