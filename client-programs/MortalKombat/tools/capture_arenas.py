from pathlib import Path
import json,subprocess,sys
ROOT=Path(__file__).resolve().parents[1]
events=[e for e in json.loads((ROOT/'build/combat-kano-inputs.json').read_text()) if e['start']<2000]
ip=ROOT/'build/arena-inputs.json';ip.write_text(json.dumps(events,indent=2))
for ident in range(7):
 pp=ROOT/f'build/arena-{ident}-patches.json';pp.write_text(json.dumps([dict(frame=f,wram_offset=0xaabc,value=ident) for f in range(1372,1800,2)],indent=2))
 subprocess.run([sys.executable,str(ROOT/'tools/capture_reference.py'),'--start','2100','--end','2360','--every','8','--output',f'arena-{ident}','--inputs',str(ip),'--patches',str(pp),'--vdp'],cwd=ROOT,check=True)
