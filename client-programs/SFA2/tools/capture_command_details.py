from capture_next_specials import *
build(trace=True)
for name,char in (('birdie',8),('akuma',2),('zangief',16)):
 plan=[]
 if name=='birdie':
  for n,mask in enumerate((P[0]|P[1],P[0]|P[2],P[1]|P[2],sum(P),sum(K))):
   plan.append(dict(profile=33+n if n<3 else 72,name='horn-variant',strength=min(n,3),super=False,inputs={t:mask for t in range(126,216)}))
 for c in cases(name):
  ph=c['profile'];grab=(name=='birdie' and (36<=ph<42 or 45<=ph<51)) or (name=='akuma' and ph==82) or (name=='zangief' and (30<=ph<36 or 42<=ph<48))
  if grab:plan.append(c)
 out=R/f'build/reference-timing/{name}-command-details';out.mkdir(exist_ok=True)
 (out/'plan.json').write_text(json.dumps(plan,indent=2));v=[c['inputs'].get(t,0) for c in plan for t in range(720)]
 p=out/'inputs.txt';p.write_text(' '.join(map(str,v)))
 subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+len(v)),'2400',str(char),'0','--sagat','14',str(p),'500'],cwd=R,check=True)
