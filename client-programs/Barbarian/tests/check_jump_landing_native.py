"""Verify landing/finish/cancel standing geometry through full packaged AVR ticks."""
from pathlib import Path
import argparse,hashlib,json,os,re,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);args=p.parse_args();args.output.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',(R/'Barbarian.h').read_text(),re.S)[0];fields={};size=0
for kind,name in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):
 n={'s8':1,'s16':2,'u16':2,'s32':4}[kind];fields[name]=(size,n);size+=n
reports=[]
for edition,name in [('original','BARBARIN.UZE'),('public','BARBCENS.UZE')]:
 d=R/'default/editions'/edition;out=args.output/edition;out.mkdir(exist_ok=True);rom=(d/name).read_bytes();(out/name).write_bytes(rom)
 sym={v[-1]:int(v[0],16)&65535 for line in (d/'Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
 cfg=out/'config.cfg';cfg.write_text('SpiRamPagesMode=3\nResidentBootloader=0\nFrameRateLimiter=0\n')
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 proc=subprocess.Popen([str(R/'build/network-emulator/cuzebox'),'--headless','--paused','--config',str(cfg.resolve()),'--api-port',str(port),str((out/name).resolve())],cwd=out,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);api=None;results=[]
 try:
  for _ in range(100):
   try:api=Api(port);break
   except OSError:time.sleep(.1)
  assert api;api.frames(600);api.command(f'WRITE_MEM SRAM {sym["barbFrontend"]&4095} 0');api.command('STEP_INTO');api.command(f'RUN_TO {sym["BarbarianTick"]//2}');api.wait()
  for victim in [0,1]:
   for mirror in [0,1]:
    for age in [21,27,28,1]:
     cancel=age==1;right=victim==mirror;other=32 if right else 5
     values=dict(frame=1000,temps=999,chrono=999,partie=2,jeu=1,sens=9 if mirror else 6,
      xA=other if victim else 20,xB=20 if victim else other,vieA=12,vieB=12,
      joueurA=mirror if victim else 24+mirror,joueurB=24+mirror if victim else mirror,
      Aoccupe=0 if victim else 1,Boccupe=1 if victim else 0,
      reftemps=1000 if victim else 1000-age,reftempsB=1000-age if victim else 1000,
      spriteA=0 if victim else 7,spriteB=7 if victim else 0,
      spriteavanceA=5 if cancel and not victim else 0,spriteavanceB=5 if cancel and victim else 0,
      xAttA=5,xAttB=32,yAttA=14,yAttB=14,
      yFA=15,yFB=15,yTA=16,yTB=16,yMA=18,yMB=18,yGA=18 if not victim else 20,yGB=18 if victim else 20,
      lancerfin=1,chronometre=45,xSPRt=400)
     for actor in 'AB':
      for k in 'FTMG':values['x'+k+actor]=values['x'+actor]+(4 if (actor=='A')==bool(not mirror) else 0)
     data=bytearray(size)
     for k,v in values.items():at,n=fields[k];data[at:at+n]=(v&((1<<(8*n))-1)).to_bytes(n,'little')
     api.command(f'WRITE_MEM SRAM {sym["barb"]&4095} '+' '.join(map(str,data)))
     api.command(f'RUN_TO {sym["BarbarianPostDisplayLogic"]//2}');api.wait();data=api.memory('SRAM',sym['barb'],size)
     def value(k):at,n=fields[k];return int.from_bytes(data[at:at+n],'little',signed=True)
     actor='B' if victim else 'A';sample={k:value(k+actor) for k in ['joueur','sprite','yG','xM','xG','decapite','spriteavance']}
     assert sample['sprite']==0 and sample['yG']==20 and sample['decapite']==1,(edition,victim,mirror,age,sample)
     assert sample['xM']==sample['xG']==20+(4 if right else 0),(edition,victim,mirror,age,sample)
     assert sample['joueur']==(mirror if cancel or age==28 else 24+mirror),(edition,victim,mirror,age,sample)
     results.append(dict(victim=victim,mirror=mirror,age=age,**sample))
     api.command('STEP_INTO');api.command(f'RUN_TO {sym["BarbarianTick"]//2}');api.wait()
  (out/'cases.json').write_text(json.dumps(results,indent=2)+'\n');reports.append(dict(edition=edition,sha256=hashlib.sha256(rom).hexdigest(),cases=len(results)));print(edition,len(results),'PASS',flush=True)
 finally:
  if api:api.close()
  proc.terminate();proc.wait(timeout=10)
(args.output/'results.json').write_text(json.dumps(reports,indent=2)+'\n')
