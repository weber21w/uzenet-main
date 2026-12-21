"""Capture successful follow-ups at all three strengths; preserve input evidence."""
import json,subprocess
from capture_final_specials import R,plan
from capture_next_specials import P,K
out=R/'build/reference-timing/rolento-followups';out.mkdir(exist_ok=True)
cases=[]
for base,new,delay,state in ((33,75,150,4),(36,78,170,10),(39,81,150,6),(72,84,170,8)):
 for strength in range(3):
  c=next(c for c in plan('rolento') if c['profile']==base+strength)
  c=dict(c,profile=new+strength,continuation_state=state,inputs=dict(c['inputs']))
  for t in range(delay,delay+5):c['inputs'][t]=(K if base==39 else P)[strength]
  cases.append(c)
(out/'plan.json').write_text(json.dumps(cases,indent=2))
p=out/'inputs.txt';p.write_text(' '.join(str(c['inputs'].get(t,0)) for c in cases for t in range(720)))
subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+720*len(cases)),'2400','14','0','--sagat','14',str(p),'999'],cwd=R,check=True)
