"""Probe the three source endurance rounds, preserving player health at entry."""
import concurrent.futures,json,subprocess,sys,struct
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
def run(match):
 name=f'endurance-{match}'
 events=[dict(start=f,end=f+2,buttons=[3]) for f in (960,1100,1360,2200)]
 events += [dict(start=f,end=f+3,buttons=[1]) for f in range(2460,2620,20)]
 patches=[dict(frame=f,wram_offset=a,value=v) for f in range(1372,2300,10) for a,v in [(0xaaba,match+1),(0xaac4,match),(0xab6a,match),(0xab8e,match),(0xaabc,4)]]
 patches += [dict(frame=2450,wram_offset=a,value=v) for a,v in [(0xcab6,73),(0xcbb6,1),(0xcb48,442),(0xcc48,458)]]
 ip=R/f'build/{name}-inputs.json';pp=R/f'build/{name}-patches.json';ip.write_text(json.dumps(events));pp.write_text(json.dumps(patches))
 subprocess.run([sys.executable,str(R/'tools/capture_reference.py'),'--start','2400','--end','3300','--every','4','--output',name,'--inputs',str(ip),'--patches',str(pp),'--vdp'],cwd=R,check=True,stdout=subprocess.DEVNULL)
 trace=[]
 for f in range(2400,3300,4):
  w=struct.unpack('<32768H',(R/f'build/{name}/{f:06}.wram').read_bytes())
  trace.append([f,*[w[o//2] for o in (0xcb80,0xcc80,0xcab6,0xcbb6,0xcab4,0xcbb4,0xaaba,0xaac4)]])
 return dict(match=match,trace=trace)
with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:results=list(pool.map(run,(7,8,9)))
(O/'campaign-reference.json').write_text(json.dumps(dict(source='Native initialization at ladder indices 7, 8, 9; player health patched once to 73 before first opponent KO',endurance=results,remaining='Second-opponent entrance, round wins, health carry and tower display require runtime implementation'),indent=2))
