from capture_next_specials import *
build();plan=[];c=next(c for c in cases('zangief') if c['profile']==47)
for gap in (48,64,80,96,112,128):
 for jump in (112,120):
  e=dict(c['inputs']);e[125]=gap<<16
  for t in range(jump,jump+3):e[t]=e.get(t,0)|(U<<16)
  plan.append(dict(c,inputs=e,gap=gap,target_jump=jump))
out=R/'build/reference-timing/zangief-heavy-aerial-probes';out.mkdir(exist_ok=True)
(out/'plan.json').write_text(json.dumps(plan,indent=2));v=[c['inputs'].get(t,0) for c in plan for t in range(720)]
p=out/'inputs.txt';p.write_text(' '.join(map(str,v)))
subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+len(v)),'2400','16','0','--sagat','14',str(p),'65535'],cwd=R,check=True)
