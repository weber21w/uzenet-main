"""Find counter-eligible contact geometry with original controller inputs."""
import json,subprocess
from capture_final_specials import R,plan
from capture_next_specials import P,K,U
from next_special_data import load
out=R/'build/reference-timing/sodom-counter-ranges';out.mkdir(exist_ok=True);cases=[]
for button in (P[2],K[2]):
 for jump in (90,108,120):
  for delay in (130,145,160):
   for gap in (0,20,40):
    c=next(c for c in plan('sodom') if c['profile']==39)
    c=dict(c,name=f'counter-{button}-{jump}-{delay}-{gap}',inputs=dict(c['inputs']))
    for t in range(jump,jump+4):c['inputs'][t]=c['inputs'].get(t,0)|(U<<16)
    c['inputs'][125]=c['inputs'].get(125,0)|(gap<<16)
    for t in range(delay,delay+5):c['inputs'][t]=c['inputs'].get(t,0)|(button<<16)
    cases.append(c)
(out/'plan.json').write_text(json.dumps(cases,indent=2))
p=out/'inputs.txt';p.write_text(' '.join(str(c['inputs'].get(t,0)) for c in cases for t in range(720)))
with (out/'capture.log').open('w') as log:
 subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+720*len(cases)),'2400','6','0','--sagat','14',str(p),'65535'],cwd=R,stdout=log,stderr=subprocess.STDOUT,check=True)
report=[]
for c in load(out):
 attached=[r['t'] for r in c['rows'] if r['b'][5]==6]
 if attached:report.append(dict(name=c['name'],attached=attached[0]))
(out/'successes.json').write_text(json.dumps(report,indent=2));print(report)
