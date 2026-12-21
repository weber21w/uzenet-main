"""Capture final-roster moves from controller input, retaining executed timelines."""
import json,subprocess,sys
from capture_next_specials import build,P,K,F,B,D,U
from final_roster import ROSTER
from pathlib import Path
R=Path(__file__).resolve().parents[1]
GROUPS={
 'adon':[(30,'jaguar-kick','qcf','k'),(33,'rising-jaguar','dp','k'),(36,'jaguar-tooth','hcb','k'),(42,'jaguar-revolver','dqcf','k'),(45,'varied-assault','dqcf','p')],
 'rose':[(30,'soul-spark','hcf','p'),(33,'soul-throw','dp','p'),(36,'soul-reflect','qcb','p'),(39,'soul-spiral','qcf','k'),(42,'aura-spark','dqcb','p'),(45,'aura-throw','dqcf','p'),(48,'soul-illusion','dqcf','k')],
 'sakura':[(30,'hadouken','qcf','p'),(36,'shououken','dp','p'),(39,'shunpuu','qcb','k'),(42,'shinkuu-hadouken','dqcf','p'),(45,'haru-ichiban','dqcb','k'),(48,'midare-zakura','dqcf','k')],
 'sodom':[(30,'jigoku-scrape','qcf','p'),(33,'butsumetsu','360','p'),(36,'daikyou','360','k'),(39,'shiraha','dp','k'),(42,'meido','dqcf','p'),(45,'tenchuu','720','p')],
 'rolento':[(30,'patriot-circle','qcf','p'),(33,'delta-air-raid','qcb','p'),(36,'delta-escape','qcb','k'),(39,'stinger','dp','k'),(42,'take-no-prisoner','dqcf','k'),(45,'mine-sweeper','dqcb','p'),(72,'delta-attack','ppp','p')],
}
DIRECTIONS={'qcf':[D,D|F,F],'qcb':[D,D|B,B],'dp':[F,D,D|F],'hcf':[B,D|B,D,D|F,F],'hcb':[F,D|F,D,D|B,B],'dqcf':[D,D|F,F,D,D|F,F],'dqcb':[D,D|B,B,D,D|B,B],'360':[F,D,B,U],'720':[D,B,U,F,D,B,U,F,D],'ppp':[0]}
def plan(name):
 result=[]
 for base,move,motion,button in GROUPS[name]:
  for strength in range(3):
   supermove=42<=base<51;buttons=P if button=='p' else K
   attack=sum(buttons[:strength+1]) if supermove else buttons[strength]
   if motion=='ppp':attack=sum(P)
   dirs=DIRECTIONS[motion];step=1 if motion=='360' else 2 if motion=='720' else 4;inputs={}
   if motion=='720':inputs[80]=inputs[81]=U
   for n,d in enumerate(dirs):
    for j in range(step):inputs[126+n*step+j]=d
   end=126+(len(dirs)-1)*step
   for j in range(5):inputs[end+j]=dirs[-1]|attack
   result.append(dict(profile=base+strength,name=move,strength=strength,super=supermove,inputs=inputs))
 return result
if __name__=='__main__':
 if '--reuse' not in sys.argv:build(trace=True)
 variant=sys.argv[sys.argv.index('--variant')+1] if '--variant' in sys.argv else 'whiff'
 for name,identity in ROSTER:
  if '--fighter' in sys.argv and name!=sys.argv[sys.argv.index('--fighter')+1]:continue
  out=R/f'build/reference-timing/{name}-specials-{variant}';out.mkdir(exist_ok=True)
  if (out/'capture-complete.txt').exists() and '--retry' not in sys.argv:continue
  cases=plan(name);(out/'plan.json').write_text(json.dumps(cases,indent=2))
  inputs=[c['inputs'].get(t,0) for c in cases for t in range(720)]
  if variant.startswith('air'):
   for n in range(len(cases)):
    inputs[n*720+125]|=20<<16
    for t in ((120,121,122) if variant=='airlate' else (108,109,110)):inputs[n*720+t]|=U<<16
  path=out/'inputs.txt';path.write_text(' '.join(map(str,inputs)))
  print(name,len(cases),'special cases',flush=True)
  with (out/'capture.log').open('w') as log:
   subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+len(inputs)),'2400',str(identity),'0','--sagat','14',str(path),'65535' if variant.startswith('air') else '999' if variant=='whiff' else '20'],cwd=R,stdout=log,stderr=subprocess.STDOUT,check=True)
  (out/'capture-complete.txt').write_text('complete\n')
