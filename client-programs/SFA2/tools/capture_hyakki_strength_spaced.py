from capture_next_specials import *
# Reuse the instrumented capture executable.
plan=[]
for strength in (1,2):
 for button in (P[0],K[0]):
  for delay in (38,44):
   gap=100 if strength==1 else 140;e=schedule('hyakki',strength);e[125]=gap<<16
   for t in range(134+delay,137+delay):e[t]=button
   plan.append(dict(profile=84,name='hyakki-contact',strength=strength,super=False,button=button,delay=delay,gap=gap,inputs=e))
out=R/'build/reference-timing/akuma-hyakki-strength-spaced';out.mkdir(exist_ok=True)
(out/'plan.json').write_text(json.dumps(plan,indent=2));v=[c['inputs'].get(t,0) for c in plan for t in range(720)]
p=out/'inputs.txt';p.write_text(' '.join(map(str,v)))
subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+len(v)),'2400','2','0','--sagat','14',str(p),'65535'],cwd=R,check=True)
