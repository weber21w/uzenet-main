"""Reproduce native boss initialization, animation, knockdown and tower captures."""
import json,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1]
inputs=[dict(start=f,end=f+2,buttons=[3]) for f in (960,1100,1360,2200)]
def capture(name,start,end,every,events,patches):
    ip=R/f'build/{name}-inputs.json';pp=R/f'build/{name}-patches.json'
    ip.write_text(json.dumps(events,indent=2));pp.write_text(json.dumps(patches,indent=2))
    subprocess.run([sys.executable,str(R/'tools/capture_reference.py'),'--start',str(start),'--end',str(end),'--every',str(every),'--output',name,'--inputs',str(ip),'--patches',str(pp),'--vdp'],check=True,cwd=R)
capture('battle-plan',1410,2071,30,inputs,[])
for name,match in [('goro',10),('shang',11)]:
    init=[dict(frame=f,wram_offset=a,value=v) for f in range(1372,2300,10) for a,v in [(0xaaba,match+1),(0xaac4,match),(0xab6a,match),(0xab8e,match),(0xaabc,4)]]
    patches=init+[dict(frame=f,wram_offset=a,value=120) for f in range(2400,4800,60) for a in (0xcab6,0xcbb6)]
    capture(name+'-native',2400,4800,2,inputs,patches)
    events=inputs+[dict(start=f,end=f+3,buttons=[1,7]) for f in range(2500,3200,20)]
    patches=init+[dict(frame=f,wram_offset=a,value=v) for f in range(2400,2850,12) for a,v in [(0xcab6,120),(0xcbb6,1),(0xcb48,442),(0xcc48,458)]]
    capture(name+'-hit',2400,3200,2,events,patches)
