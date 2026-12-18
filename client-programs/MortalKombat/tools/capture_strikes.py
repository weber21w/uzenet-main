"""Native six-button high/low attacks, uppercuts and hit/damage references."""
import json,subprocess,sys,argparse
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
FIGHTERS=['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion']
NAMES=['high-punch','low-punch','high-kick','low-kick','uppercut','roundhouse','crouch-high-kick','crouch-low-kick']
KEYS=[[10],[1],[11],[8],[5,10],[6,11],[5,11],[5,8]]
def capture(fighter,close=False):
    events=[e for e in json.loads((ROOT/f'build/combat-{fighter}-inputs.json').read_text()) if e['start']<2050];patches=[]
    for n in range(24):
        base=2100+n*100;start=base+20;keys=KEYS[n%8]
        for off,val in [(0xcb48,442),(0xcb4a,0),(0xcc48,474 if n>=16 else 500 if n>=8 else 582),(0xcc4a,0),(0xcab6,120),(0xcbb6,120)]:patches.append(dict(frame=base,wram_offset=off,value=val))
        if 5 in keys:events.append(dict(start=start-10,end=start+36,buttons=[k for k in keys if k in [5,6]]))
        events.append(dict(start=start,end=start+4,buttons=keys))
    ip=ROOT/f'build/strikes-{fighter}-inputs.json';ip.write_text(json.dumps(events,indent=2))
    pp=ROOT/f'build/strikes-{fighter}-patches.json';pp.write_text(json.dumps(patches,indent=2))
    subprocess.run([sys.executable,str(ROOT/'tools/capture_reference.py'),'--start','3700' if close else '2100','--end','4500','--every','2','--output',('strikes-close-' if close else 'strikes-')+fighter,'--inputs',str(ip),'--patches',str(pp),'--six-button','--vdp'],check=True,cwd=ROOT)
def capture_roundhouse(fighter):
    # Isolate this hit: the preceding uppercut can leave the defender knocked down.
    events=[e for e in json.loads((ROOT/f'build/combat-{fighter}-inputs.json').read_text()) if e['start']<2050]
    events.append(dict(start=2120,end=2124,buttons=[6,11]))
    ip=ROOT/f'build/round-damage-{fighter}-inputs.json';ip.write_text(json.dumps(events,indent=2))
    patches=[dict(frame=2100,wram_offset=off,value=val) for off,val in [(0xcb48,442),(0xcb4a,0),(0xcc48,500),(0xcc4a,0),(0xcab6,120),(0xcbb6,120)]]
    pp=ROOT/f'build/round-damage-{fighter}-patches.json';pp.write_text(json.dumps(patches,indent=2))
    subprocess.run([sys.executable,str(ROOT/'tools/capture_reference.py'),'--start','2100','--end','2300','--every','2','--output','round-damage-'+fighter,'--inputs',str(ip),'--patches',str(pp),'--six-button','--vdp'],check=True,cwd=ROOT)
if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--fighter');parser.add_argument('--close',action='store_true');a=parser.parse_args()
    for f in ([a.fighter] if a.fighter else FIGHTERS):
        capture(f,a.close)
        if f in ('kano','sub-zero'):capture_roundhouse(f)
