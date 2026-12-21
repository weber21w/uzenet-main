"""Controller probes for Bull Horn variants and Hyakki branches."""
from capture_next_specials import *
build(trace=True)
for name,char in (('birdie',8),('akuma',2)):
 plan=[]
 if name=='birdie':
  for kind,buttons in [('p',P),('k',K)]:
   for pair in ((0,1),(0,2),(1,2)):
    for hold in (3,90,240):
     e={t:buttons[pair[0]]|buttons[pair[1]] for t in range(126,126+hold)}
     plan.append(dict(profile=33,name=f'horn-{kind}-{pair}-{hold}',strength=0,super=False,inputs=e))
 else:
  for strength in range(3):
   for button in (0,P[0],K[0],P[0]|K[0]):
    for delay in (8,20,32):
     e=schedule('hyakki',strength)
     for t in range(134+delay,137+delay):e[t]=button
     plan.append(dict(profile=84+strength,name=f'hyakki-{button}-{delay}',strength=strength,super=False,inputs=e))
 out=R/f'build/reference-timing/{name}-branch-probes';out.mkdir(exist_ok=True)
 (out/'plan.json').write_text(json.dumps(plan,indent=2));v=[c['inputs'].get(t,0) for c in plan for t in range(720)]
 p=out/'inputs.txt';p.write_text(' '.join(map(str,v)))
 subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+len(v)),'2400',str(char),'0','--sagat','14',str(p),'20'],cwd=R,check=True)
