"""Execute airborne roll contact/reaction through a full packaged AVR tick."""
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
  for attacker in [0,1]:
   for mirror in [0,1]:
    right=attacker==mirror;direction=1 if right else -1;victim=1-attacker
    for phase in [7,14,21]:
     for health in [1,12]:
      ax=15-(direction*(2 if phase==14 else 4) if attacker==0 else 0);vx=15+direction
      values=dict(frame=1000,temps=999,chrono=999,partie=2,jeu=1,sens=9 if mirror else 6,
       xA=ax if attacker==0 else vx,xB=ax if attacker==1 else vx,vieA=health,vieB=health,
       joueurA=(32+2*mirror) if attacker==0 else 24+mirror,joueurB=(32+2*mirror) if attacker==1 else 24+mirror,
       Aoccupe=1,Boccupe=1,reftemps=1000-phase if attacker==0 else 986,reftempsB=1000-phase-1 if attacker==1 else 986,
       spriteA=7 if victim==0 else {7:12,14:13,21:14}[phase],spriteB=7 if victim==1 else {7:12,14:13,21:14}[phase],
       xAttA=ax+(5 if right else -1) if attacker==0 else vx,xAttB=ax+(5 if right else -1) if attacker==1 else vx,
       yAttA=20 if attacker==0 else 14,yAttB=20 if attacker==1 else 14,
       yFA=15,yFB=15,yTA=16,yTB=16,yMA=18,yMB=18,yGA=18 if victim==0 else 20,yGB=18 if victim==1 else 20,
       lancerfin=1,chronometre=45,xSPRt=400)
      for actor in 'AB':
       for k in 'FTMG':values['x'+k+actor]=values['x'+actor]+(4 if (actor=='A')==bool(not mirror) else 0)
      data=bytearray(size)
      for k,v in values.items():at,n=fields[k];data[at:at+n]=(v&((1<<(8*n))-1)).to_bytes(n,'little')
      api.command(f'WRITE_MEM SRAM {sym["barb"]&4095} '+' '.join(map(str,data)))
      api.command(f'RUN_TO {sym["BarbarianPostDisplayLogic"]//2}');api.wait();data=api.memory('SRAM',sym['barb'],size)
      def value(k):at,n=fields[k];return int.from_bytes(data[at:at+n],'little',signed=True)
      hurt=phase!=14;wanthealth=health-int(hurt);wantstate=(78+mirror if health==1 else 69+2*mirror) if hurt else 73+2*mirror
      actual=dict(attacker=attacker,mirror=mirror,phase=phase,initial_health=health,health=value('vieB' if victim else 'vieA'),state=value('joueurB' if victim else 'joueurA'),score=value('scoreB' if attacker else 'scoreA'))
      assert actual['health']==wanthealth and actual['state']==wantstate and actual['score']==(100 if hurt else 0),(edition,actual,wanthealth,wantstate)
      results.append(actual);api.command('STEP_INTO');api.command(f'RUN_TO {sym["BarbarianTick"]//2}');api.wait()
  (out/'cases.json').write_text(json.dumps(results,indent=2)+'\n');reports.append(dict(edition=edition,sha256=hashlib.sha256(rom).hexdigest(),cases=len(results)));print(edition,len(results),'PASS',flush=True)
 finally:
  if api:api.close()
  proc.terminate();proc.wait(timeout=10)
(args.output/'results.json').write_text(json.dumps(reports,indent=2)+'\n')
