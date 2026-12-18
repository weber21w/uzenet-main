"""Controlled directional jumps in the supplied ROM; no physics RAM patches."""
import concurrent.futures,json,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1]
FIGHTERS=['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion']
def capture(job):
 f,d=job;name=f'physics-{f}-{d}-clear';out=R/'build'/name
 other=560 if d=='backward' else 700
 if (out/'capture.json').exists() and any(p['wram_offset']==0xcc48 and p['value']==other for p in json.loads((out/'capture.json').read_text())['patches']):return name
 events=[dict(start=2340,end=2480 if d=='held' else 2342,buttons=[4] if d=='held' else [4,7 if d=='forward' else 6])]
 ip=R/'build'/f'{name}-inputs.json';ip.write_text(json.dumps(events))
 patches=[dict(frame=2336,wram_offset=o,value=v) for o,v in [(0xcb48,460),(0xcb4a,0),(0xcc48,other),(0xcc4a,0)]]
 pp=R/'build'/f'{name}-patches.json';pp.write_text(json.dumps(patches))
 subprocess.run([sys.executable,str(R/'tools/capture_reference.py'),'--resume',str(R/f'build/walk-{f}/final.state'),'--resume-frame','2280','--start','2336','--end','2500' if d=='held' else '2420','--every','1','--output',name,'--inputs',str(ip),'--patches',str(pp),'--vdp'],check=True,cwd=R,stdout=subprocess.DEVNULL)
 return name
if __name__=='__main__':
 with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
  for name in pool.map(capture,[(f,d) for f in FIGHTERS for d in ['forward','backward']]+[('kano','held')]):print(name,flush=True)
