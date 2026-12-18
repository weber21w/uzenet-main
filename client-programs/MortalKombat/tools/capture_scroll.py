from pathlib import Path
import json,subprocess,sys,struct
R=Path(__file__).resolve().parents[1]
for ident in range(7):
 base=next((R/f'build/arena-{ident}').glob('*.wram')).read_bytes();patches=json.loads((R/f'build/arena-{ident}-patches.json').read_text())
 patches += [dict(frame=2150,wram_offset=off,value=struct.unpack_from('<H',base,off)[0]+192) for off in (0xcb48,0xcc48)]
 pp=R/f'build/arena-scroll-{ident}.json';pp.write_text(json.dumps(patches))
 subprocess.run([sys.executable,str(R/'tools/capture_reference.py'),'--start','2144','--end','2200','--every','8','--output',f'arena-scroll-{ident}','--inputs',str(R/'build/arena-inputs.json'),'--patches',str(pp),'--vdp'],check=True)

