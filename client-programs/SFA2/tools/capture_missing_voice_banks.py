"""Controller-driven original Birdie, Dhalsim and Sakura audio evidence."""
import argparse,json,os,subprocess
from pathlib import Path
from capture_next_specials import schedule,cases as birdie_cases,P,K,F,B,D,U
from capture_final_specials import plan as final_cases

R=Path(__file__).resolve().parents[1];O=R/'build/voice-restoration'
p=argparse.ArgumentParser();p.add_argument('fighter',choices=['birdie','dhalsim','sakura']);a=p.parse_args()
who=a.fighter;identity={'birdie':8,'dhalsim':15,'sakura':13}[who]
def dhalsim_cases():
 result=[]
 for base,name,level in [(30,'hadou',False),(33,'red-hadou',False),(36,'blast',False),(42,'gou-shoryu',True),(45,'revenger-k',True)]:
  for strength in range(3):
   inputs=schedule('red-hadou'if name=='blast'else name,strength,level)
   if name=='blast':inputs={t:(v&~sum(P))|(K[strength]if v&sum(P)else 0)for t,v in inputs.items()}
   result.append(dict(profile=base+strength,name=name,strength=strength,super=level,inputs=inputs))
 for profile,name in enumerate(('teleport-forward-p','teleport-back-p','teleport-forward-k','teleport-back-k'),78):
  result.append(dict(profile=profile,name=name,strength=2,super=False,inputs=schedule(name,2)))
 return result
groups=[]
for distance in (16,180):
 moves=birdie_cases('birdie')if who=='birdie'else dhalsim_cases()if who=='dhalsim'else final_cases('sakura')
 moves += [dict(name='normal-'+str(i),inputs={t:button for t in range(126,130)})for i,button in enumerate(P+K)]
 moves += [dict(name='taunt',inputs={t:1<<2 for t in range(126,130)}),dict(name='throw',inputs={t:F|P[2]for t in range(126,130)})]
 groups.append(('moves-'+str(distance),distance,720,0,moves))
groups += [('damage',16,360,0,[dict(name='damage-'+str(i),inputs={t:button<<16 for t in range(126,130)})for i,button in enumerate(P+K)]),
           ('ko-win',16,1500,2,[dict(name='win',inputs={t:P[2]for t in range(126,130)})]),
           ('ko-lose',16,900,1,[dict(name='lose',inputs={t:P[2]<<16 for t in range(126,130)})])]
for name,distance,period,ko,cases in groups:
 folder=O/who/name;folder.mkdir(parents=True,exist_ok=True)
 if (folder/'complete').exists():continue
 (folder/'plan.json').write_text(json.dumps(dict(fighter=who,original_id=identity,opponent_id=0,period=period,distance=distance,ko=ko,cases=cases),indent=2)+'\n')
 (folder/'inputs.txt').write_text(' '.join(str(c['inputs'].get(t,0))for c in cases for t in range(period)))
 env=dict(os.environ,SFA2_VOICE_ALL_CHANNELS='1',SFA2_VOICE_COMMANDS='1',SFA2_VOICE_STEPS='1',SFA2_VOICE_BOOT_STEPS='1',SFA2_VOICE_BOOT_START='1200',SFA2_VOICE_BOOT_STOP='1700',SFA2_VOICE_DISTANCE=str(distance))
 with (folder/'capture.log').open('w')as log:
  subprocess.run([str(O/'capture'),str(R/'assets/Street Fighter Alpha 2 (USA).sfc'),str(folder),str(identity),str(folder/'inputs.txt'),str(period),str(ko),'0'],env=env,cwd=R,stdout=log,stderr=log,check=True)
 (folder/'complete').write_text('complete\n');print(who,name,'captured',flush=True)
