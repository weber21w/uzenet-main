"""Probe follow-up button gates using original controller-driven execution."""
import json, subprocess
from capture_final_specials import R, plan
from capture_next_specials import P,K
out=R/'build/reference-timing/rolento-followup-probes';out.mkdir(exist_ok=True)
cases=[]
for base in (30,33,36,39,72):
 for delay in (150,170,190,210):
  c=next(c for c in plan('rolento') if c['profile']==base)
  c=dict(c,name=f'{base}-follow-{delay}',inputs=dict(c['inputs']))
  for t in range(delay,delay+5):c['inputs'][t]=K[0] if base==39 else P[0]
  cases.append(c)
(out/'plan.json').write_text(json.dumps(cases,indent=2))
p=out/'inputs.txt';p.write_text(' '.join(str(c['inputs'].get(t,0)) for c in cases for t in range(720)))
subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+720*len(cases)),'2400','14','0','--sagat','14',str(p),'999'],cwd=R,check=True)
from next_special_data import load,special_rows
for c in load(out):
 seq=special_rows(c);states=[]
 for i,r in enumerate(seq):
  state=(r['a'][7],r['a'][8])
  if not states or state!=states[-1][1]:states.append((i,state))
 print(c['name'],len(seq),states,flush=True)
