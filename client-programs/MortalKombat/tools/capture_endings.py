"""Capture native first-round knockdowns/victories; only remaining HP is patched."""
import argparse,json,subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--fighter');p.add_argument('--every',type=int,default=1);p.add_argument('--end',type=int,default=2700);a=p.parse_args()
fighters=['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion']
for fighter in ([a.fighter] if a.fighter else fighters):
    original=json.loads((ROOT/f'build/combat-{fighter}-inputs.json').read_text())
    for action in ['knockdown','victory']:
        events=[e for e in original if e['start']<2350]
        events.append(dict(start=2350,end=2352,buttons=[1],port=1 if action=='knockdown' else 0))
        folder=f'ending-{fighter}-{action}'
        inputs=ROOT/f'build/{folder}-inputs.json';inputs.write_text(json.dumps(events,indent=2))
        patches=ROOT/f'build/{folder}-patches.json'
        patches.write_text(json.dumps([dict(frame=2340,wram_offset=0xcab6 if action=='knockdown' else 0xcbb6,value=1)],indent=2))
        subprocess.run([sys.executable,str(ROOT/'tools/capture_reference.py'),'--start','2340','--end',str(a.end),'--every',str(a.every),'--output',folder,'--inputs',str(inputs),'--patches',str(patches),'--vdp'],check=True,cwd=ROOT)
