"""Measure native endurance opponents and transitions without forcing action states."""
import ctypes as C,json,struct,sys,subprocess,concurrent.futures
from pathlib import Path
from capture_reference import capture
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
NAMES=['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion']

def run(player,match):
 name=f'endurance-detail-{player}-{match}';folder=R/'build'/name
 events=[e for e in json.loads((R/f'build/combat-{NAMES[player]}-inputs.json').read_text()) if not e.get('port',0) and e['start']<1400]
 events.append(dict(start=2200,end=2202,buttons=[3]))
 patches=[dict(frame=f,wram_offset=a,value=v) for f in range(1372,2300,10) for a,v in [(0xaaba,match+1),(0xaac4,match),(0xab6a,match),(0xab8e,match),(0xaabc,4)]]
 if not (folder/'initial.state').exists():
  capture(start=2400,end=2401,output=name,inputs=events,patches=patches,vdp=True,six_button=True)
  (folder/'initial.state').write_bytes((folder/'final.state').read_bytes())
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
  def r(o):return int.from_bytes(C.string_at(mem+o,2),'little')
  def w(o,v):C.memmove(mem+o,struct.pack('<H',v),2)
  trace=[];first=r(0xcc80);ko=None;second=None
  for t in range(900):
   # Stabilize the victim's health only before the first genuine contact.
   # Keep P1 safe from CPU retaliation, but never touch health after the KO.
   if ko is None:
    for a,v in [(0xcab6,73),(0xcbb6,1),(0xcb48,442),(0xcc48,458)]:w(a,v)
   advance([1] if t%20<3 and ko is None else [])
   row=[r(o) for o in (0xcb80,0xcc80,0xcab6,0xcbb6,0xcab4,0xcbb4,0xcb48,0xcc48,0xcc4c,0xaaba,0xaac4)]
   trace.append(row)
   if ko is None and row[3]==0:ko=t
   if ko is not None and second is None and row[1]<7 and row[3]==120:second=t
   if ko is not None:
    (folder/f'{t:03}.wram').write_bytes(C.string_at(mem,65536))
   if second is not None and t>second+100:break
  result=dict(player=player,match=match,first=first,ko=ko,second=second,trace=trace)
  (folder/'trace.json').write_text(json.dumps(result,indent=2));print(player,match,first,ko,second,trace[second] if second is not None else None,flush=True)
 capture(end=0,start=999999,output=name,resume=folder/'initial.state',six_button=True,experiment=experiment)

if __name__=='__main__':
 if len(sys.argv)>1:run(int(sys.argv[1]),int(sys.argv[2]))
 else:
  jobs=[(p,m) for p in range(7) for m in (7,8,9)]
  def child(job):subprocess.run([sys.executable,__file__,*map(str,job)],check=True)
  with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:list(pool.map(child,jobs))
  rows=[json.loads((R/f'build/endurance-detail-{p}-{m}/trace.json').read_text()) for p,m in jobs]
  (O/'endurance-reference.json').write_text(json.dumps(rows,indent=2))


