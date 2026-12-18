"""Capture native paired throws for every original attacker/victim matchup."""
import argparse,concurrent.futures,json,struct,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
F=json.loads((O/'assets.json').read_text())['fighters']
ids=[0,1,5,6,2,3,4]
# Player two starts on Sub-Zero. Select before either confirmation.
paths=[[6,6],[6],[],[7],[6,5],[6,5,7],[6,5,7,7]]
parser=argparse.ArgumentParser();parser.add_argument('--attacker',type=int);args=parser.parse_args()
def run(pair):
 a,v=pair;folder=f'throw-pair-{a}-{v}';out=R/'build'/folder
 if (out/'capture.json').exists() and (out/'002235.wram').exists():
  raw=(out/'002120.wram').read_bytes()
  if [struct.unpack_from('<H',raw,x)[0] for x in (0xcb80,0xcc80)]==[ids[a],ids[v]]:return
 events=[e for e in json.loads((R/f'build/combat-{F[a]}-inputs.json').read_text()) if e['start']<2050]
 events += [dict(start=1320+i*10,end=1322+i*10,buttons=[d],port=1) for i,d in enumerate(paths[v])]
 events += [dict(start=2120,end=2124,buttons=[11])]
 patches=[dict(frame=2110,wram_offset=o,value=value) for o,value in [(0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,482),(0xcc4a,0)]]
 ip=R/f'build/{folder}-inputs.json';pp=R/f'build/{folder}-patches.json'
 ip.write_text(json.dumps(events));pp.write_text(json.dumps(patches))
 subprocess.run([sys.executable,str(R/'tools/capture_reference.py'),'--start','2119','--end','2236','--every','1','--output',folder,'--inputs',str(ip),'--patches',str(pp),'--six-button','--vdp'],cwd=R,check=True,stdout=subprocess.DEVNULL)
 raw=(out/'002120.wram').read_bytes();actual=[struct.unpack_from('<H',raw,x)[0] for x in (0xcb80,0xcc80)]
 assert actual==[ids[a],ids[v]],(folder,actual,ids[a],ids[v])
 health=[struct.unpack_from('<H',(out/f'{t:06}.wram').read_bytes(),0xcbb6)[0] for t in range(2120,2236)]
 assert min(health)<120,(folder,'throw did not connect')
 print(folder,'verified',120-min(health),flush=True)
with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
 list(pool.map(run,[(a,v) for a in (range(7) if args.attacker is None else [args.attacker]) for v in range(7)]))
