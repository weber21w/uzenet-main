"""Measure all corrected A attacks in both packaged AVR editions at logic ticks."""
from pathlib import Path
import argparse,hashlib,json,os,re,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True)
p.add_argument('--emulator',type=Path,default=R/'build/network-emulator/cuzebox');args=p.parse_args()
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
args.output.mkdir(parents=True,exist_ok=True)
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',(R/'Barbarian.h').read_text(),re.S)[0]
fields={};size=0
for kind,name in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):
 n={'s8':1,'s16':2,'u16':2,'s32':4}[kind];fields[name]=(size,n);size+=n
plan=json.loads((R/'data/amiga-rom-attack-timing.json').read_text())['rows'][:8];reports=[]
for edition,romname in [('original','BARBARIN.UZE'),('public','BARBCENS.UZE')]:
 d=R/'default/editions'/edition;out=args.output/edition;out.mkdir(exist_ok=True)
 rom=(d/romname).read_bytes();(out/romname).write_bytes(rom)
 sym={v[-1]:int(v[0],16)&65535 for line in (d/'Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
 cfg=out/'config.cfg';cfg.write_text('SpiRamPagesMode=3\nResidentBootloader=0\nFrameRateLimiter=0\n')
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 proc=subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--config',str(cfg.resolve()),'--api-port',str(port),str((out/romname).resolve())],cwd=out,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 api=None;traces=[]
 try:
  for _ in range(100):
   try:api=Api(port);break
   except OSError:time.sleep(.1)
  assert api;api.frames(600)
  api.command(f'WRITE_MEM SRAM {sym["barbFrontend"]&4095} 0')
  api.command('STEP_INTO');api.command(f'RUN_TO {sym["BarbarianTick"]//2}');api.wait()
  for row in plan:
   values=dict(frame=1000,temps=999,chrono=999,reftemps=1000,reftempsB=1000,
      partie=2,jeu=1,xA=12,xB=30,yFA=15,yFB=15,yTA=16,yTB=16,yMA=18,yMB=18,yGA=20,yGB=20,
      sens=6,vieA=12,vieB=12,lancerfin=1,chronometre=45,xSPRt=400,
      joueurA=row['port_state'],Aoccupe=1,xAttA=12,xAttB=34,
                    xFA=16,xTA=16,xMA=16,xGA=16,xFB=30,xTB=30,xMB=30,xGB=30)
   data=bytearray(size)
   for key,v in values.items():at,n=fields[key];data[at:at+n]=v.to_bytes(n,'little')
   api.command(f'WRITE_MEM SRAM {sym["barb"]&4095} '+' '.join(map(str,data)))
   samples=[]
   for tick in range(row['duration']+1):
    api.command(f'RUN_TO {sym["BarbarianLogicPostB"]//2}');api.wait()
    data=api.memory('SRAM',sym['barb'],size)
    def value(key):at,n=fields[key];return int.from_bytes(data[at:at+n],'little',signed=True)
    age=value('temps')-1000
    assert age==tick,(edition,row['name'],age,tick)
    sample={k:value(k) for k in ['temps','joueurA','spriteA','Aoccupe','xA','xAttA']};samples.append(sample)
    if tick<row['duration']:
     assert value('spriteA')==row['poses'][tick//7],(edition,row['name'],tick,sample)
     assert value('Aoccupe')==1
     pulse=(tick%7==0 and bool(row['attack_profiles'][tick//7]))
     assert (value('xAttA')!=value('xA'))==pulse,(edition,row['name'],tick,sample,pulse)
    else:assert value('Aoccupe')==0
    api.command('STEP_INTO')
   traces.append(dict(name=row['name'],ticks=samples));print(edition,row['name'],'PASS',flush=True)
   api.command(f'RUN_TO {sym["BarbarianTick"]//2}');api.wait()
  (out/'traces.json').write_text(json.dumps(traces,indent=2)+'\n')
  reports.append(dict(edition=edition,sha256=hashlib.sha256(rom).hexdigest(),attacks=len(traces),logical_states=sum(len(x['ticks']) for x in traces)))
 finally:
  if api:api.close()
  proc.terminate();proc.wait(timeout=10)
(args.output/'results.json').write_text(json.dumps(reports,indent=2)+'\n')
