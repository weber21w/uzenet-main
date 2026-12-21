"""Probe Shiraha Catch against original ground and jumping attacks."""
import json,subprocess
from capture_final_specials import R,plan
from capture_next_specials import P,K,U
from next_special_data import load,special_rows
out=R/'build/reference-timing/sodom-counter-probes';out.mkdir(exist_ok=True)
cases=[]
for air in (False,True):
 for delay in (130,145,160,175):
  for strength in range(3):
   c=next(c for c in plan('sodom') if c['profile']==39+strength)
   c=dict(c,name=f'counter-{int(air)}-{delay}',inputs=dict(c['inputs']))
   if air:
    for t in range(108,112):c['inputs'][t]=U<<16
   for t in range(delay,delay+5):c['inputs'][t]=c['inputs'].get(t,0)|(K[2]<<16)
   cases.append(c)
(out/'plan.json').write_text(json.dumps(cases,indent=2))
p=out/'inputs.txt';p.write_text(' '.join(str(c['inputs'].get(t,0)) for c in cases for t in range(720)))
with (out/'capture.log').open('w') as log:
 subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+720*len(cases)),'2400','6','0','--sagat','14',str(p),'20'],cwd=R,stdout=log,stderr=subprocess.STDOUT,check=True)
report=[]
for c in load(out):
 rows=special_rows(c);attached=[r['t'] for r in rows if r['b'][5]==6]
 report.append(dict(name=c['name'],strength=c['strength'],attached=attached[:1],hp=min(word['a'][62] for word in c['rows'])))
(out/'summary.json').write_text(json.dumps(report,indent=2));print(report)
