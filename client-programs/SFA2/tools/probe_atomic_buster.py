from capture_next_specials import *
plan=[]
for jump in (90,96,100,104,108,112):
 for step in (1,2):
  dirs=[D,B,U,F,D,B,U,F,D];e={}
  e[jump]=e[jump+1]=U
  for n,d in enumerate(dirs):
   for j in range(step):e[126+n*step+j]=d
  end=126+(len(dirs)-1)*step
  for t in range(end,end+3):e[t]=D|P[0]
  plan.append(dict(profile=42,name=f'jump{jump}-step{step}',strength=0,super=True,inputs=e))
out=R/'build/reference-timing/zangief-atomic-probes';out.mkdir(exist_ok=True)
(out/'plan.json').write_text(json.dumps(plan,indent=2));v=[c['inputs'].get(t,0) for c in plan for t in range(720)];p=out/'inputs.txt';p.write_text(' '.join(map(str,v)))
subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+len(v)),'2400','16','0','--sagat','14',str(p),'20'],cwd=R,check=True)
