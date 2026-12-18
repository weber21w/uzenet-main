"""Controlled native standing punch, kick, and hit-reaction captures."""
import json,subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
paths={'johnny-cage':[6],'kano':[],'sub-zero':[7],'sonya':[7,7],'raiden':[5],'liu-kang':[5,7],'scorpion':[5,7,7]}
for name,directions in paths.items():
    events=[dict(start=960,end=962,buttons=[3]),dict(start=1100,end=1102,buttons=[3]),dict(start=1300,end=1302,buttons=[3],port=1)]
    events += [dict(start=1320+i*10,end=1322+i*10,buttons=[d]) for i,d in enumerate(directions)]
    events += [dict(start=1360,end=1362,buttons=[3]),dict(start=1370,end=1372,buttons=[3],port=1),
               dict(start=2050,end=2090,buttons=[7]),dict(start=2150,end=2152,buttons=[1]),dict(start=2230,end=2232,buttons=[8]),
               dict(start=2300,end=2330,buttons=[6],port=1),dict(start=2350,end=2352,buttons=[1],port=1)]
    script=ROOT/f'build/combat-{name}-inputs.json';script.write_text(json.dumps(events,indent=2))
    subprocess.run([sys.executable,str(ROOT/'tools/capture_reference.py'),'--start','2140','--end','2400','--every','1','--output',f'combat-{name}','--inputs',str(script),'--vdp'],check=True,cwd=ROOT)
