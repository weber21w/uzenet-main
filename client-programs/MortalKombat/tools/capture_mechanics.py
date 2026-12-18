"""Reproducible native basic-attack and special-move capture sessions."""
import argparse,json,subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
FIGHTERS=['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion']
# Libretro Genesis three-button mapping: punch=1, block=0, kick=8.
PROJECTILES=[[[6],[7,1]],[[0,6],[0],[0,7]],[[6],[5],[7,1]],[[6,1]],[[6],[5],[7,1]],[[7],[],[7,1]],[[6],[],[6,1]]]
RUSHES=[[[6],[7,8]],[[0,7],[0,5],[0,6],[0,4],[0,7]],[[6,0,8]],[[7],[6,1]],[[6],[],[6],[7]],[[7],[],[7,8]],[[5],[6,1]]]
def make(fighter):
    f=FIGHTERS.index(fighter);events=[e for e in json.loads((ROOT/f'build/combat-{fighter}-inputs.json').read_text()) if e['start']<2050];patches=[];actions=[]
    for n,action in enumerate(['uppercut','sweep','crouch-kick','air-punch','air-kick','throw','projectile','rush','extra']):
        base=2100+n*160;start=base+20;end=base+140
        for off,val in [(0xcb48,442),(0xcb4a,0),(0xcc48,458 if action=='throw' else 582),(0xcc4a,0),(0xcab6,120),(0xcbb6,120)]:patches.append(dict(frame=base,wram_offset=off,value=val))
        def event(a,b,keys):events.append(dict(start=a,end=b,buttons=keys))
        if action=='uppercut':event(start-10,start+24,[5]);event(start,start+3,[1])
        elif action=='sweep':event(start,start+3,[6,8])
        elif action=='crouch-kick':event(start-10,start+24,[5]);event(start,start+3,[8])
        elif action.startswith('air-'):event(start,start+2,[4]);event(start+12,start+15,[1 if action=='air-punch' else 8])
        elif action=='throw':event(start,start+3,[7,1])
        else:
            pattern=PROJECTILES[f] if action=='projectile' else RUSHES[f] if action=='rush' else ([[0,1]] if f==0 else [[5,0,1,8]] if f==3 else [[5],[],[5],[4]] if f==4 else [[1]])
            if f==1 and action in ('projectile','rush'):event(start-6,start+len(pattern)*6+6,[0])
            for j,keys in enumerate(pattern):event(start+j*6,start+j*6+5,keys)
        actions.append(dict(action=action,start=start,end=end))
    ip=ROOT/f'build/mechanics-{fighter}-inputs.json';ip.write_text(json.dumps(events,indent=2))
    pp=ROOT/f'build/mechanics-{fighter}-patches.json';pp.write_text(json.dumps(patches,indent=2))
    (ROOT/f'build/mechanics-{fighter}-actions.json').write_text(json.dumps(actions,indent=2))
    return ip,pp
if __name__=='__main__':
    a=argparse.ArgumentParser();a.add_argument('--fighter');a.add_argument('--every',type=int,default=2);args=a.parse_args()
    for f in ([args.fighter] if args.fighter else FIGHTERS):
        ip,pp=make(f)
        subprocess.run([sys.executable,str(ROOT/'tools/capture_reference.py'),'--start','2100','--end','3520','--every',str(args.every),'--output','mechanics-'+f,'--inputs',str(ip),'--patches',str(pp),'--vdp'],check=True,cwd=ROOT)
