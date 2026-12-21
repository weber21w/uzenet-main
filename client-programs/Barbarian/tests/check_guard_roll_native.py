"""Compare crouch/guard roll range and immunity in full packaged AVR ticks with the original rules."""
from pathlib import Path
import argparse,hashlib,json,os,re,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);args=p.parse_args();args.output.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',(R/'Barbarian.h').read_text(),re.S)[0];fields={};size=0
for kind,name in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):
 n={'s8':1,'s16':2,'u16':2,'s32':4}[kind];fields[name]=(size,n);size+=n
targets=json.loads((R/'data/amiga-guard-roll.json').read_text())['targets']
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
  for target in targets:
   for attacker in [0,1]:
    for mirror in [0,1]:
     right=attacker==mirror;direction=1 if right else -1;victim=1-attacker
     for phase in [7,14,21]:
      for gap in range(3):
       for health in [1,12]:
        target_age=10 if target['name']=='high_prep_late' else 3
        ax=15-(direction*(2 if phase==14 else 4) if attacker==0 else 0);vx=15+direction*gap
        values=dict(frame=1000,temps=999,chrono=999,partie=2,jeu=1,sens=9 if mirror else 6,
         xA=ax if attacker==0 else vx,xB=ax if attacker==1 else vx,vieA=health,vieB=health,
         joueurA=(32+2*mirror) if attacker==0 else target['states'][mirror],joueurB=(32+2*mirror) if attacker==1 else target['states'][mirror],
         Aoccupe=1,Boccupe=1,reftemps=1000-phase if attacker==0 else 1000-target_age,reftempsB=1000-phase-1 if attacker==1 else 1000-target_age,
         spriteA=target['picture'] if victim==0 else {7:12,14:13,21:14}[phase],spriteB=target['picture'] if victim==1 else {7:12,14:13,21:14}[phase],
         xAttA=ax+(5 if right else -1) if attacker==0 else vx,xAttB=ax+(5 if right else -1) if attacker==1 else vx,
         yAttA=20 if attacker==0 else 14,yAttB=20 if attacker==1 else 14,
         yFA=15,yFB=15,yTA=16,yTB=16,yMA=18,yMB=18,yGA=20,yGB=20,
         protegeDA=target['guard_flag'] if victim==0 else 0,protegeDB=target['guard_flag'] if victim==1 else 0,
        protegeHA=int(target['name']=='high_held' and victim==0),protegeHB=int(target['name']=='high_held' and victim==1),
        assisA=int(target['name']=='crouch_held' and victim==0),assisB=int(target['name']=='crouch_held' and victim==1),
        lancerfin=1,chronometre=45,xSPRt=400)
        for actor in 'AB':
         for k in 'FTMG':values['x'+k+actor]=values['x'+actor]+(4 if (actor=='A')==bool(not mirror) else 0)
        data=bytearray(size)
        for k,v in values.items():at,n=fields[k];data[at:at+n]=(v&((1<<(8*n))-1)).to_bytes(n,'little')
        api.command(f'WRITE_MEM SRAM {sym["barb"]&4095} '+' '.join(map(str,data)))
        api.command(f'RUN_TO {sym["BarbarianPostDisplayLogic"]//2}');api.wait();data=api.memory('SRAM',sym['barb'],size)
        def value(k):at,n=fields[k];return int.from_bytes(data[at:at+n],'little',signed=True)
        trip=not target['roll_immune'] and gap<=(phase==14);state=value('joueurB' if victim else 'joueurA')
        actual=dict(target=target['name'],attacker=attacker,mirror=mirror,phase=phase,gap=gap,initial_health=health,health=value('vieB' if victim else 'vieA'),state=state,score=value('scoreB' if attacker else 'scoreA'))
        assert actual['health']==health and actual['score']==0 and (state==(73+2*mirror if trip else target['states'][mirror])),(edition,actual,trip)
        if target['name']=='middle_prep':assert value('decapiteB' if victim else 'decapiteA')==1
        if target['name']=='middle_exit' and not trip:assert value('protegeDB' if victim else 'protegeDA')==2
        results.append(actual);api.command('STEP_INTO');api.command(f'RUN_TO {sym["BarbarianTick"]//2}');api.wait()
   print(edition,target['name'],'PASS',flush=True)
  (out/'cases.json').write_text(json.dumps(results,indent=2)+'\n');reports.append(dict(edition=edition,sha256=hashlib.sha256(rom).hexdigest(),cases=len(results)));print(edition,len(results),'PASS',flush=True)
 finally:
  if api:api.close()
  proc.terminate();proc.wait(timeout=10)
(args.output/'results.json').write_text(json.dumps(reports,indent=2)+'\n')
