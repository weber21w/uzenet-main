"""Controller-driven original Dhalsim special and super captures."""
import sys,json,subprocess
from pathlib import Path
from capture_next_specials import schedule,P,K,F,B,D,U
R=Path(__file__).resolve().parents[1]
plan=[]
for base,name,level in [(30,'hadou',False),(33,'red-hadou',False),(36,'blast',False),(42,'gou-shoryu',True),(45,'revenger-k',True)]:
 for strength in range(3):
  inputs=schedule('red-hadou' if name=='blast' else name,strength,level)
  if name=='blast':inputs={t:(v&~sum(P))|((v&sum(P))<<0 and K[strength]) for t,v in inputs.items()}
  plan.append(dict(profile=base+strength,name=name,strength=strength,super=level,inputs=inputs))
for profile,name in enumerate(('teleport-forward-p','teleport-back-p','teleport-forward-k','teleport-back-k'),78):plan.append(dict(profile=profile,name=name,strength=2,super=False,inputs=schedule(name,2)))
d=R/'build/reference-timing/dhalsim-specials-whiff';d.mkdir(exist_ok=True)
(d/'plan.json').write_text(json.dumps(plan,indent=2));inputs=[p['inputs'].get(t,0) for p in plan for t in range(720)];(d/'inputs.txt').write_text(' '.join(map(str,inputs)))
subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(d),str(2400+len(inputs)),'2400','15','0','--sagat','14',str(d/'inputs.txt'),'999'],cwd=R,check=True)
