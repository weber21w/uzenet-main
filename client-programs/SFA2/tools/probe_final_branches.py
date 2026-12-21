"""Controller-driven probes for unfinished repeat/charge/super branches."""
import json,subprocess
from capture_final_specials import R,plan,DIRECTIONS
from capture_next_specials import P,K,D,F,B
from next_special_data import load,special_rows
for name,char,base in [('rolento',14,30),('sakura',13,30),('adon',5,47)]:
 out=R/f'build/reference-timing/{name}-branch-details';out.mkdir(exist_ok=True)
 cases=[]
 for mode in ('p','k','qcf'):
  for delay in (145,160,180,200):
   c=next(c for c in plan(name) if c['profile']==base)
   c=dict(c,name=f'{name}-{mode}-{delay}',inputs=dict(c['inputs']))
   for t in range(delay,350,12):
    if mode=='qcf':
     for n,d in enumerate((D,D|F,F)):
      for j in range(3):c['inputs'][t+3*n+j]=d|(P[0] if n==2 else 0)
    else:
     for j in range(4):c['inputs'][t+j]=(P if mode=='p' else K)[0]
   cases.append(c)
 (out/'plan.json').write_text(json.dumps(cases,indent=2))
 p=out/'inputs.txt';p.write_text(' '.join(str(c['inputs'].get(t,0)) for c in cases for t in range(720)))
 if not (out/'capture-complete.txt').exists():
  with (out/'capture.log').open('w') as log:
   subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+720*len(cases)),'2400',str(char),'0','--sagat','14',str(p),'999'],cwd=R,stdout=log,stderr=subprocess.STDOUT,check=True)
  (out/'capture-complete.txt').write_text('complete\n')
 report=[]
 for c in load(out):
  seq=special_rows(c);states=[]
  for i,r in enumerate(seq):
   state=[r['a'][7],r['a'][8]]
   if not states or state!=states[-1][1]:states.append([i,state])
  report.append(dict(name=c['name'],updates=len(seq),states=states))
 (out/'branch-summary.json').write_text(json.dumps(report,indent=2))
 print(name,json.dumps(report),flush=True)
