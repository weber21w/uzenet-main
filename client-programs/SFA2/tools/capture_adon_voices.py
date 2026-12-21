"""Original-ROM controller, CPU-command and DSP evidence for Adon's calls."""
import json,os,subprocess
from pathlib import Path
from capture_final_specials import plan
from capture_next_specials import P,K,F
R=Path(__file__).resolve().parents[1]
for distance in (16,180):
    folder=R/f'build/voice-restoration/adon/moves-{distance}'
    folder.mkdir(parents=True,exist_ok=True)
    cases=plan('adon')
    cases += [dict(name='normal-'+str(i),inputs={t:b for t in range(126,130)})for i,b in enumerate(P+K)]
    cases += [dict(name='taunt',inputs={t:4 for t in range(126,130)}),
              dict(name='throw',inputs={t:F|P[2]for t in range(126,130)})]
    period=720
    (folder/'plan.json').write_text(json.dumps(dict(fighter='adon',original_id=5,opponent_id=0,
        distance=distance,period=period,cases=cases),indent=2)+'\n')
    (folder/'inputs.txt').write_text(' '.join(str(c['inputs'].get(t,0))for c in cases for t in range(period)))
    env=dict(os.environ,SFA2_VOICE_ALL_CHANNELS='1',SFA2_VOICE_COMMANDS='1',SFA2_VOICE_STEPS='1',
             SFA2_VOICE_DISTANCE=str(distance))
    with(folder/'capture.log').open('w')as log:
        subprocess.run([str(R/'build/voice-restoration/capture'),str(R/'assets/Street Fighter Alpha 2 (USA).sfc'),
            str(folder),'5',str(folder/'inputs.txt'),str(period),'0','0'],env=env,cwd=R,stdout=log,stderr=log,check=True)
    print('Captured Adon',distance,flush=True)
