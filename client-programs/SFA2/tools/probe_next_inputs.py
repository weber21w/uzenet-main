"""Resolve ambiguous motions against the supplied original, preserving evidence."""
from capture_next_specials import *
for name,char in (('akuma',2),('zangief',16)):
 plan=[]
 if name=='akuma':
  plan=[dict(profile=42+s,name='gou-hadou',strength=s,super=True,inputs=schedule('gou-hadou',s,True)) for s in range(3)]
  plan.append(dict(profile=82,name='demon',strength=2,super=True,inputs=schedule('demon',2)))
 else:
  for direction in ([F,D,B,U,F,D,B,U,F],[D,B,U,F,D,B,U,F,D],[F,F|D,D,D|B,B,B|U,U,U|F,F,F|D,D,D|B,B,B|U,U,U|F,F]):
   for buffer in ('none','punch','crouch-kick','jump'):
    e={126+n:v for n,v in enumerate(direction)}
    last=126+len(direction)-1
    for t in range(last,last+3):e[t]=direction[-1]|P[0]
    if buffer=='punch':e[118]=e[119]=P[2]
    if buffer=='crouch-kick':e[118]=e[119]=D|K[2]
    if buffer=='jump':
     e={t+35:v for t,v in e.items()};e[110]=e[111]=U
    plan.append(dict(profile=42,name='final-atomic-'+buffer+'-'+str(len(direction)),strength=0,super=True,inputs=e))
 out=R/f'build/reference-timing/{name}-input-probes';out.mkdir(exist_ok=True)
 (out/'plan.json').write_text(json.dumps(plan,indent=2));inputs=[c['inputs'].get(t,0) for c in plan for t in range(720)]
 path=out/'inputs.txt';path.write_text(' '.join(map(str,inputs)))
 print(name,len(plan),'input probes',flush=True)
 subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+len(inputs)),'2400',str(char),'0','--sagat','14',str(path),'20'],cwd=R,check=True)
