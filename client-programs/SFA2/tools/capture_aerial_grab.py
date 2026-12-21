from capture_next_specials import *
plan=[]
for c in cases('zangief'):
 if c['profile'] not in (45,46,47):continue
 for start in (112,120,128,136):
  e=dict(c['inputs'])
  for t in range(start,start+3):e[t]=e.get(t,0)|(U<<16)
  plan.append(dict(c,inputs=e,target_jump=start))
out=R/'build/reference-timing/zangief-aerial-grab-probes';out.mkdir(exist_ok=True)
(out/'plan.json').write_text(json.dumps(plan,indent=2));v=[c['inputs'].get(t,0) for c in plan for t in range(720)]
p=out/'inputs.txt';p.write_text(' '.join(map(str,v)))
subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+len(v)),'2400','16','0','--sagat','14',str(p),'32'],cwd=R,check=True)
