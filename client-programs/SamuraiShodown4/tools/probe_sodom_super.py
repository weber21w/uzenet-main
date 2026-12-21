import json,subprocess
from capture_final_specials import R,plan,P,U,F,D,B
cases=[]
for delay in (0,40,60,80,90,100,110,120):
 for step in (1,2,3,4):
  inputs={delay:U,delay+1:U} if delay else {}
  dirs=[D,B,U,F,D,B,U,F,D]
  for n,d in enumerate(dirs):
   for j in range(step):inputs[126+n*step+j]=d
  end=126+8*step
  for j in range(4):inputs[end+j]=D|P[0]
  cases.append(dict(profile=45,name=f'tenchuu-{delay}-{step}',strength=0,super=True,inputs=inputs))
out=R/'build/reference-timing/sodom-super-probes';out.mkdir(exist_ok=True)
(out/'plan.json').write_text(json.dumps(cases,indent=2));p=out/'inputs.txt';p.write_text(' '.join(str(c['inputs'].get(t,0)) for c in cases for t in range(720)))
subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+720*len(cases)),'2400','6','0','--sagat','14',str(p),'20'],cwd=R,check=True)
from next_special_data import load,special_rows
for c in load(out):
 rows=special_rows(c)
 if rows:print(c['name'],len(rows),sum(r['b'][5]==6 for r in rows))
