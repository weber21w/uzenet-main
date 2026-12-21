import json,subprocess,sys
sys.path.insert(0,'tools')
from capture_final_specials import R,plan
out=R/'build/reference-timing/sodom-counter-success';out.mkdir(exist_ok=True)
cases=[]
for s in range(3):
 c=next(c for c in plan('sodom') if c['profile']==39+s)
 c=dict(c,name='counter-success',inputs=dict(c['inputs']))
 for t in range(108,112):c['inputs'][t]=c['inputs'].get(t,0)|(16<<16)
 c['inputs'][125]=c['inputs'].get(125,0)|(40<<16)
 for t in range(145,150):c['inputs'][t]=c['inputs'].get(t,0)|(2048<<16)
 cases.append(c)
(out/'plan.json').write_text(json.dumps(cases,indent=2))
p=out/'inputs.txt';p.write_text(' '.join(str(c['inputs'].get(t,0)) for c in cases for t in range(720)))
subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),'4560','2400','6','0','--sagat','14',str(p),'65535'],cwd=R,check=True)
