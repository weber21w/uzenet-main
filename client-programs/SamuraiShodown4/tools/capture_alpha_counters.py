"""Controller-driven Alpha Counter probes after an opponent's standing HK."""
import json,subprocess,sys
name=sys.argv[1] if len(sys.argv)>1 else "ryu"
identity=int(sys.argv[2]) if len(sys.argv)>2 else 0
from capture_next_specials import R,P,K,B,D
from next_special_data import load
out=R/f'build/reference-timing/alpha-counter-{name}';out.mkdir(exist_ok=True);cases=[]
for kick in (False,True):
 for delay in (136,140,144,148,152,156):
  inputs={t:B for t in range(10,delay+4)}
  for t in range(126,132):inputs[t]=inputs.get(t,0)|(K[2]<<16)
  for n,d in enumerate((B,B|D,D)):
   for j in range(2):inputs[delay+n*2+j]=d|((K[0] if kick else P[0]) if n==2 else 0)
  cases.append(dict(name=f'{"kick" if kick else "punch"}-{delay}',strength=0,super=False,profile=0,inputs=inputs))
(out/'plan.json').write_text(json.dumps(cases,indent=2))
p=out/'inputs.txt';p.write_text(' '.join(str(c['inputs'].get(t,0)) for c in cases for t in range(720)))
with (out/'capture.log').open('w') as log:
 subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+720*len(cases)),'2400',str(identity),'0','--sagat','14',str(p),'20'],cwd=R,stdout=log,stderr=subprocess.STDOUT,check=True)
results=[]
for c in load(out):
 rows=[r for r in c['rows'] if r['a'][6]==14 and r['a'][190]==96]
 results.append(dict(name=c['name'],counter_ticks=len(rows),meter=sorted(set(r['a'][190] for r in rows)),first=rows[0]['t'] if rows else None))
(out/'results.json').write_text(json.dumps(results,indent=2));print(json.dumps(results,indent=2))
