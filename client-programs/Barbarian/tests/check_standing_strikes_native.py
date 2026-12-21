"""Standing-target strike boundaries and scored reactions in both packaged editions."""
from pathlib import Path
import argparse,hashlib,json,os,re,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);args=p.parse_args();args.output.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',(R/'Barbarian.h').read_text(),re.S)[0];fields={};size=0
for kind,name in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):
 n={'s8':1,'s16':2,'u16':2,'s32':4}[kind];fields[name]=(size,n);size+=n
targets=[('neck',46,14,7,16,125,2),('middle',48,14,6,18,100,1),('knee',50,14,7,20,100,2),('web_first',52,7,5,20,100,0),('web_second',52,21,5,20,100,0),('kick',54,7,5,20,125,0),('headbutt',56,7,4,16,200,0),('decapitation',58,28,6,16,5000,2),('front',60,14,7,15,125,2)]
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
  for name,state,age,offset,height,points,extra in targets:
   for attacker in [0,1]:
    for mirror in [0,1]:
     right=attacker==mirror;direction=1 if right else -1;victim=1-attacker
     for gap in range(4,9):
      ax=15;vx=15+direction*gap
      values=dict(frame=1000,temps=999,chrono=999,partie=2,jeu=1,sens=9 if mirror else 6,
       xA=ax if attacker==0 else vx,xB=ax if attacker==1 else vx,vieA=12,vieB=12,
       joueurA=state+mirror if attacker==0 else mirror,joueurB=state+mirror if attacker==1 else mirror,
       Aoccupe=1 if attacker==0 else 0,Boccupe=1 if attacker==1 else 0,
       reftemps=1000-age if attacker==0 else 1000,reftempsB=999-age if attacker==1 else 1000,
       xAttA=ax+(offset if right else 4-offset) if attacker==0 else vx+(4 if mirror else 0),
       xAttB=ax+(offset if right else 4-offset) if attacker==1 else vx+(0 if mirror else 4),
       yAttA=height if attacker==0 else 14,yAttB=height if attacker==1 else 14,
       yFA=15,yFB=15,yTA=16,yTB=16,yMA=18,yMB=18,yGA=20,yGB=20,
       decapiteA=1,decapiteB=1,levier1=5,levier2=5,lancerfin=1,chronometre=45,xSPRt=400)
      for actor in 'AB':
       for k in 'FTMG':values['x'+k+actor]=values['x'+actor]+(4 if (actor=='A')==bool(not mirror) else 0)
      data=bytearray(size)
      for k,v in values.items():at,n=fields[k];data[at:at+n]=(v&((1<<(8*n))-1)).to_bytes(n,'little')
      api.command(f'WRITE_MEM SRAM {sym["barb"]&4095} '+' '.join(map(str,data)))
      api.command(f'RUN_TO {sym["BarbarianPostDisplayLogic"]//2}');api.wait();data=api.memory('SRAM',sym['barb'],size)
      def value(k):at,n=fields[k];return int.from_bytes(data[at:at+n],'little',signed=True)
      hit=gap<=4+extra
      actual=dict(attack=name,attacker=attacker,mirror=mirror,gap=gap,expected_hit=hit,health=value('vieB' if victim else 'vieA'),state=value('joueurB' if victim else 'joueurA'),score=value('scoreB' if attacker else 'scoreA'))
      assert actual['score']==(points if hit else 0),(edition,actual)
      assert actual['health']==(0 if hit and state==58 else 11 if hit else 12),(edition,actual)
      results.append(actual);api.command('STEP_INTO');api.command(f'RUN_TO {sym["BarbarianTick"]//2}');api.wait()
   print(edition,name,'PASS',flush=True)
  (out/'cases.json').write_text(json.dumps(results,indent=2)+'\n');reports.append(dict(edition=edition,sha256=hashlib.sha256(rom).hexdigest(),cases=len(results)));print(edition,len(results),'PASS',flush=True)
 finally:
  if api:api.close()
  proc.terminate();proc.wait(timeout=10)
(args.output/'results.json').write_text(json.dumps(reports,indent=2)+'\n')
