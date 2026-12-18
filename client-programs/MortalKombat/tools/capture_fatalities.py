import json,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1]
names=['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion']
patterns=[[[7],[],[7],[],[7,1]],[[6],[],[6],[],[6,1]],[[7],[5],[7,1]],[[7],[],[7],[6],[],[6,0]],[[7],[6],[],[6],[],[6,1]],[[0,5],[0,6],[0,4],[0,7],[0,5]],[[0,4],[0],[0,4]]]
for i,name in enumerate(names):
 if name not in ('kano','liu-kang','scorpion'):continue
 events=[e for e in json.loads((R/f'build/combat-{name}-inputs.json').read_text()) if e['start']<2050]
 events += [dict(start=t,end=t+2,buttons=[1]) for t in (2350,3600)]
 patches=[]
 for t in (2340,3590):
  patches += [dict(frame=t,wram_offset=o,value=v) for o,v in [(0xcb48,500),(0xcb4a,0),(0xcc48,544),(0xcc4a,0),(0xcbb6,1)]]
 patches += [dict(frame=3680,wram_offset=o,value=v) for o,v in [(0xcb48,500),(0xcb4a,0),(0xcc48,544 if i in (0,1,2,4) else 600 if i==6 else 660),(0xcc4a,0)]]
 for j,keys in enumerate(patterns[i]):events.append(dict(start=3690+j*5,end=3694+j*5,buttons=keys))
 if i in (1,4,5,6):events.append(dict(start=3685,end=3690+(len(patterns[i])-1)*5+(5 if i==5 else 0),buttons=[0]))
 ip=R/f'build/fatal-{name}-inputs.json';ip.write_text(json.dumps(events));pp=R/f'build/fatal-{name}-patches.json';pp.write_text(json.dumps(patches))
 subprocess.run([sys.executable,str(R/'tools/capture_reference.py'),'--start','3580','--end','4250','--every','8','--output','fatal-'+name,'--inputs',str(ip),'--patches',str(pp),'--vdp'],check=True)
