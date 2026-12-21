from capture_next_specials import *
build()
for name,char in (('birdie',8),('akuma',2),('zangief',16)):
 plan=cases(name)
 jobs=[('whiff',500,plan)]
 if name=='akuma':jobs.append(('corrected',20,[c for c in plan if c['profile'] in (42,43,44,82)]))
 if name=='zangief':
  jobs.append(('corrected',20,[c for c in plan if c['profile'] in (42,43,44)]))
  air=[dict(c,inputs=dict(c['inputs'])) for c in plan if c['profile'] in (45,46,47)]
  for c in air:
   for t in (108,109,110):c['inputs'][t]=c['inputs'].get(t,0)|(U<<16)
  jobs.append(('airhit',32,air))
 if name=='birdie':jobs.append(('midhit',80,[c for c in plan if 45<=c['profile']<=50]))
 for variant,gap,plan in jobs:
  out=R/f'build/reference-timing/{name}-specials-{variant}';out.mkdir(exist_ok=True)
  (out/'plan.json').write_text(json.dumps(plan,indent=2));v=[c['inputs'].get(t,0) for c in plan for t in range(720)]
  p=out/'inputs.txt';p.write_text(' '.join(map(str,v)))
  print(name,variant,len(plan),flush=True)
  subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+len(v)),'2400',str(char),'0','--sagat','14',str(p),str(gap)],cwd=R,check=True)
