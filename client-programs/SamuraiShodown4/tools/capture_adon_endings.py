"""Probe Varied Assault finishers without overwriting the initial super input."""
import json,subprocess
from capture_final_specials import R,plan
from capture_next_specials import P,K
from next_special_data import load,special_rows
for variant,gap in [('whiff',999),('hit',20)]:
 out=R/f'build/reference-timing/adon-endings-{variant}';out.mkdir(exist_ok=True)
 cases=[]
 for mode in ('none','p','k'):
  for strength in range(3):
   c=next(c for c in plan('adon') if c['profile']==45+strength)
   c=dict(c,name='varied-'+mode,inputs=dict(c['inputs']))
   if mode!='none':
    for t in range(160,400,8):
     for j in range(3):c['inputs'][t+j]=(P if mode=='p' else K)[0]
   cases.append(c)
 (out/'plan.json').write_text(json.dumps(cases,indent=2))
 p=out/'inputs.txt';p.write_text(' '.join(str(c['inputs'].get(t,0)) for c in cases for t in range(720)))
 with (out/'capture.log').open('w') as log:
  subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+720*len(cases)),'2400','5','0','--sagat','14',str(p),str(gap)],cwd=R,stdout=log,stderr=subprocess.STDOUT,check=True)
 result=[]
 for c in load(out):
  seq=special_rows(c);states=[]
  for i,r in enumerate(seq):
   if not states or r['a'][7]!=states[-1][1]:states.append([i,r['a'][7]])
  result.append(dict(name=c['name'],strength=c['strength'],updates=len(seq),states=states))
 (out/'summary.json').write_text(json.dumps(result,indent=2));print(variant,result,flush=True)
