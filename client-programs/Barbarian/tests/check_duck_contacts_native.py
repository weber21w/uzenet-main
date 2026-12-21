"""Ducking upper-strike immunity and nonfatal crouch-transition decapitation."""
from pathlib import Path
import argparse,hashlib,json,os,re,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);args=p.parse_args();args.output.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',(R/'Barbarian.h').read_text(),re.S)[0];fields={};size=0
for kind,name in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):
 n={'s8':1,'s16':2,'u16':2,'s32':4}[kind];fields[name]=(size,n);size+=n
targets=[('crouch_held',[27,30],10,3),('knee_0',[50,51],24,2),('knee_7',[50,51],10,9),('knee_14',[50,51],25,16),('knee_21',[50,51],25,23),('knee_28',[50,51],10,30),('crouch_entry',[26,29],9,3),('crouch_rise',[28,31],9,3)]
moves=[('neck',46,14,7,16),('headbutt',56,7,4,16),('decapitation',58,28,6,16),('front',60,14,7,15)]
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
  for target,states,picture,target_age in targets:
   for move,state,age,offset,height in moves:
    transition=picture==9
    if transition and state not in (46,58):continue
    for attacker in [0,1]:
     for mirror in [0,1]:
      right=attacker==mirror;direction=1 if right else -1;victim=1-attacker
      for gap in ([1,2,3] if transition else [1,3,5]):
       for health in [1,12]:
        ax=15;vx=15+direction*gap
        values=dict(frame=1000,temps=999,chrono=999,partie=2,jeu=1,sens=9 if mirror else 6,
         xA=ax if attacker==0 else vx,xB=ax if attacker==1 else vx,vieA=health,vieB=health,
         joueurA=state+mirror if attacker==0 else states[mirror],joueurB=state+mirror if attacker==1 else states[mirror],
         spriteA=0 if attacker==0 else picture,spriteB=0 if attacker==1 else picture,
         Aoccupe=1,Boccupe=1,
         reftemps=1000-age if attacker==0 else 1000-target_age,reftempsB=999-age if attacker==1 else 1000-target_age,
         xAttA=ax+(offset if right else 4-offset) if attacker==0 else vx+(4 if mirror else 0),
         xAttB=ax+(offset if right else 4-offset) if attacker==1 else vx+(0 if mirror else 4),
         yAttA=height if attacker==0 else 14,yAttB=height if attacker==1 else 14,
         yFA=15,yFB=15,yTA=16,yTB=16,yMA=18,yMB=18,yGA=20,yGB=20,
         decapiteA=1,decapiteB=1,lancerfin=1,chronometre=45,xSPRt=400)
        for actor in 'AB':
         for k in 'FTMG':values['x'+k+actor]=values['x'+actor]+(4 if (actor=='A')==bool(not mirror) else 0)
        # Publish the actual crouch upper boxes, not the standing ones.
        if states[0] in (26,27,28):
         mask=(8 if victim==mirror else 7) if states[0]==26 else (12 if victim==mirror else 3)
         for i,k in enumerate('FTMG'):values['x'+k+('B' if victim else 'A')]=vx+(4 if mask&(1<<i) else 0)
         values['assisB' if victim else 'assisA']=int(states[0]==27)
        data=bytearray(size)
        for k,v in values.items():at,n=fields[k];data[at:at+n]=(v&((1<<(8*n))-1)).to_bytes(n,'little')
        api.command(f'WRITE_MEM SRAM {sym["barb"]&4095} '+' '.join(map(str,data)))
        api.command(f'RUN_TO {sym["BarbarianPostDisplayLogic"]//2}');api.wait();data=api.memory('SRAM',sym['barb'],size)
        def value(k):at,n=fields[k];return int.from_bytes(data[at:at+n],'little',signed=True)
        hit=transition and gap<=(3 if state==46 else 2)
        actual=dict(target=target,attack=move,attacker=attacker,mirror=mirror,gap=gap,initial_health=health,hit=hit,health=value('vieB' if victim else 'vieA'),state=value('joueurB' if victim else 'joueurA'),score=value('scoreB' if attacker else 'scoreA'))
        assert actual['score']==(125 if hit else 0),(edition,actual)
        assert actual['health']==health-int(hit),(edition,actual)
        if not hit:assert actual['state']==states[mirror],(edition,actual)
        if hit and state==58:assert actual['state']==(78+mirror if health==1 else 69+2*mirror),(edition,actual)
        results.append(actual);api.command('STEP_INTO');api.command(f'RUN_TO {sym["BarbarianTick"]//2}');api.wait()
   print(edition,target,'PASS',flush=True)
  (out/'cases.json').write_text(json.dumps(results,indent=2)+'\n');reports.append(dict(edition=edition,sha256=hashlib.sha256(rom).hexdigest(),cases=len(results)));print(edition,len(results),'PASS',flush=True)
 finally:
  if api:api.close()
  proc.terminate();proc.wait(timeout=10)
(args.output/'results.json').write_text(json.dumps(reports,indent=2)+'\n')
