"""Read-only full contact/reaction scoring audit using the packaged AVR ROM."""
from pathlib import Path
import argparse,json,hashlib,os,re,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,default=R/'build/amiga-gameplay-fix/native-hits');p.add_argument('--rom-dir',type=Path,default=R/'default');args=p.parse_args()
out=args.output.resolve();out.mkdir(parents=True,exist_ok=True)
points={r['port_state']:r['points'] for r in json.loads((R/'data/amiga-rom-gameplay.json').read_text())['points']}
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
romdir=args.rom_dir.resolve();romname='BARBCENS.UZE' if (romdir/'BARBCENS.UZE').exists() and not (romdir/'BARBARIN.UZE').exists() else 'BARBARIN.UZE'
rom=(romdir/romname).read_bytes();(out/romname).write_bytes(rom)
sym={v[-1]:int(v[0],16)&65535 for l in (romdir/'Barbarian.sym').read_text().splitlines() if len(v:=l.split())==3}
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',(R/'Barbarian.h').read_text(),re.S)[0];fields={};size=0
for kind,n in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):
 c={'s8':1,'s16':2,'u16':2,'s32':4}[kind];fields[n]=(size,c);size+=c
cfg=out/'config.cfg';cfg.write_text('SpiRamPagesMode=3\nResidentBootloader=0\nFrameRateLimiter=0\n')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
proc=subprocess.Popen([str(R/'build/network-emulator/cuzebox'),'--headless','--paused','--config',str(cfg),'--api-port',str(port),str(out/romname)],cwd=out,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
api=None;rows=[]
try:
 for _ in range(100):
  try:api=Api(port);break
  except OSError:time.sleep(.1)
 assert api;api.frames(600);api.command(f'WRITE_MEM SRAM {sym["barbFrontend"]&4095} 0')
 def run(name):
  api.command('STEP_INTO');api.command(f'RUN_TO {sym[name]//2}');api.wait()
 for state,age,height in [(46,14,16),(48,14,18),(50,14,20),(52,21,20),(54,7,20),(56,7,16),(58,28,16),(60,14,15)]:
  expected=points[state]
  run('BarbarianLogicPostAPreB')
  v=dict(frame=2000,temps=1000+age,chrono=1000,reftemps=1000,reftempsB=1000,chronometre=45,partie=2,jeu=1,
    xA=12,xB=16,yFA=15,yFB=15,yTA=16,yTB=16,yMA=18,yMB=18,yGA=20,yGB=20,
    xFA=16,xTA=16,xMA=16,xGA=16,xFB=16,xTB=16,xMB=16,xGB=16,
    vieA=12,vieB=12,sens=6,Aoccupe=1,Boccupe=0,decapiteB=1,randSeed=1234,
    lancerfin=1,distance=4,xSPRt=400,xAttA=12,xAttB=20,yAttA=height,yAttB=14,
    joueurA=state,GOTOU=26)
  data=bytearray(size)
  for key,value in v.items():at,n=fields[key];data[at:at+n]=value.to_bytes(n,'little')
  api.command(f'WRITE_MEM SRAM {sym["barb"]&4095} '+' '.join(map(str,data)))
  api.command(f'WRITE_MEM SRAM {sym["bladeLevel"]&4095} 0 0')
  run('BarbarianPostDisplayLogic')
  data=api.memory('SRAM',sym['barb'],size)
  def get(key):at,n=fields[key];return int.from_bytes(data[at:at+n],'little')
  row=dict(attack_state=state,age=age,score=get('scoreA'),victim_state=get('joueurB'),health=get('vieB'))
  assert row['score']==expected,row
  rows.append(row);print(row,flush=True)
finally:
 if api:api.close()
 proc.terminate();proc.wait(timeout=10)
(out/'results.json').write_text(json.dumps(dict(rom_sha256=hashlib.sha256(rom).hexdigest(),rows=rows),indent=2)+'\n')
