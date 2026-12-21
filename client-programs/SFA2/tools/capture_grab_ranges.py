from capture_next_specials import *
build()
for name,char in (('birdie',8),('akuma',2),('zangief',16)):
 selected=[c for c in cases(name) if (36<=c['profile']<=41 if name=='birdie' else c['profile']==82 if name=='akuma' else 30<=c['profile']<=35 or 42<=c['profile']<=44)]
 plan=[]
 for c in selected:
  for gap in range(20,85,4):
   e=dict(c['inputs']);e[125]=gap<<16
   plan.append(dict(c,inputs=e,gap=gap,period=360))
 out=R/f'build/reference-timing/{name}-grab-ranges';out.mkdir(exist_ok=True)
 (out/'plan.json').write_text(json.dumps(plan,indent=2));v=[c['inputs'].get(t,0) for c in plan for t in range(360)]
 p=out/'inputs.txt';p.write_text(' '.join(map(str,v)));print(name,len(plan),'range probes',flush=True)
 subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+len(v)),'2400',str(char),'0','--sagat','14',str(p),'65535','360'],cwd=R,check=True)
