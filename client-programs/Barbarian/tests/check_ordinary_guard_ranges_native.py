"""Native ordinary-attack guard boundaries from executed original reaction facts."""
from pathlib import Path
import argparse,hashlib,json,os,re,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument("--targets",nargs="+");p.add_argument('--phases',action='store_true');p.add_argument('--output',type=Path,required=True);args=p.parse_args();args.output.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',(R/'Barbarian.h').read_text(),re.S)[0];fields={};size=0
for kind,name in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):
 n={'s8':1,'s16':2,'u16':2,'s32':4}[kind];fields[name]=(size,n);size+=n
targets=[('high_first',[38,40],6,3,0),('high_late',[38,40],17,10,0),('high_held',[39,41],17,17,0),('middle_prep',[42,44],17,3,0),('middle_held',[43,45],18,10,1),('middle_exit',[28,31],17,3,2),('neck_windup',[46,47],17,3,0)]
if args.targets:targets=[row for row in targets if row[0] in args.targets]
if args.phases:targets=[('high_late',[38,40],17,age,0) for age in [8,13,14]]
moves=[('neck',46,14,7,16,20),('middle',48,14,6,18,23),('knee',50,14,7,20,25),('web_first',52,7,5,20,27),('web_second',52,21,5,20,29),('kick',54,7,5,20,31),('headbutt',56,7,4,16,33)]
if args.phases:moves=[row for row in moves if row[0] in ('neck','knee')]
facts=json.loads((R/'data/amiga-ordinary-guard.json').read_text());selectors=dict(high_first=80,high_late=75,high_held=81,middle_prep=63,middle_held=24,middle_exit=64,neck_windup=65)

reports=[]
for edition,name in [('original','BARBARIN.UZE'),('public','BARBCENS.UZE')]:
 d=R/'default/editions'/edition;out=args.output/edition;out.mkdir(exist_ok=True);rom=(d/name).read_bytes();(out/name).write_bytes(rom)
 sym={v[-1]:int(v[0],16)&65535 for line in (d/'Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
 clash_address=next(v for k,v in sym.items() if k=='BarbarianClashSound' or k.startswith('BarbarianClashSound.'))
 cfg=out/'config.cfg';cfg.write_text('SpiRamPagesMode=3\nResidentBootloader=0\nFrameRateLimiter=0\n')
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 proc=subprocess.Popen([str(R/'build/network-emulator/cuzebox'),'--headless','--paused','--config',str(cfg.resolve()),'--api-port',str(port),str((out/name).resolve())],cwd=out,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);api=None;results=[]
 try:
  for _ in range(100):
   try:api=Api(port);break
   except OSError:time.sleep(.1)
  assert api;api.frames(600);api.command('PROFILE ON');api.command(f'WRITE_MEM SRAM {sym["barbFrontend"]&4095} 0');api.command('STEP_INTO');api.command(f'RUN_TO {sym["BarbarianTick"]//2}');api.wait()
  for target,states,picture,target_age,guard_flag in targets:
   for move,state,age,offset,height,attack_picture in moves:
    # Same-state neck clashes have a separate global precheck. Isolated
    # contact fixtures cover this pair; do not infer its full-duel behavior.
    if move=='neck' and target=='neck_windup':continue
    profile=next((r for r in facts['profiles'][move] if r['victim_selector']==selectors[target]),None)
    limit=4+max(profile['allowed_distances']) if profile else 4
    for attacker in [0,1]:
     for mirror in [0,1]:
      right=attacker==mirror;direction=1 if right else -1;victim=1-attacker
      for gap in [limit-1,limit,limit+1]:
       for health in [1,12]:
        ax=15;vx=15+direction*gap
        values=dict(frame=1000,temps=999,chrono=999,partie=2,jeu=1,sens=9 if mirror else 6,distance=gap,
         xA=ax if attacker==0 else vx,xB=ax if attacker==1 else vx,vieA=health,vieB=health,
         joueurA=state+mirror if attacker==0 else states[mirror],joueurB=state+mirror if attacker==1 else states[mirror],
         spriteA=attack_picture if attacker==0 else picture,spriteB=attack_picture if attacker==1 else picture,Aoccupe=1,Boccupe=1,
         reftemps=1000-age if attacker==0 else 1000-target_age,reftempsB=999-age if attacker==1 else 1000-target_age,
         xAttA=ax+(offset if right else 4-offset) if attacker==0 else vx+(4 if mirror else 0),
         xAttB=ax+(offset if right else 4-offset) if attacker==1 else vx+(0 if mirror else 4),
         yAttA=height if attacker==0 else 14,yAttB=height if attacker==1 else 14,
         yFA=15,yFB=15,yTA=16,yTB=16,yMA=18,yMB=18,yGA=20,yGB=20,
         decapiteA=int(target!='middle_held' or victim!=0),decapiteB=int(target!='middle_held' or victim!=1),protegeDA=guard_flag if victim==0 else 0,protegeDB=guard_flag if victim==1 else 0,
         protegeHA=int(target=='high_held' and victim==0),protegeHB=int(target=='high_held' and victim==1),
         lancerfin=1,chronometre=45,xSPRt=400)
        for actor in 'AB':
         for k in 'FTMG':values['x'+k+actor]=values['x'+actor]+(4 if (actor=='A')==bool(not mirror) else 0)
        data=bytearray(size)
        for k,v in values.items():at,n=fields[k];data[at:at+n]=(v&((1<<(8*n))-1)).to_bytes(n,'little')
        before=api.command(f'READ_PROFILE {clash_address//2} 1')['samples'][0]['hits']
        api.command(f'WRITE_MEM SRAM {sym["barb"]&4095} '+' '.join(map(str,data)))
        api.command(f'RUN_TO {sym["BarbarianPostDisplayLogic"]//2}');api.wait();data=api.memory('SRAM',sym['barb'],size)
        def value(k):at,n=fields[k];return int.from_bytes(data[at:at+n],'little',signed=True)
        clash=api.command(f'READ_PROFILE {clash_address//2} 1')['samples'][0]['hits']-before
        original_gap=max(0,gap-4)
        matches=[r for r in facts['profiles'][move] if r['victim_selector']==selectors[target] and original_gap in r['allowed_distances']]
        reaction=matches[0] if matches else None
        hit=bool(reaction and reaction['next_state']!=0)
        block=bool(reaction and reaction['next_state']==0)
        expected_health=health-int(hit)
        expected_score=reaction['points'] if hit else 0
        actual=dict(target=target,attack=move,attacker=attacker,mirror=mirror,gap=gap,initial_health=health,hit=hit,block=block,health=value('vieB' if victim else 'vieA'),state=value('joueurB' if victim else 'joueurA'),score=value('scoreB' if attacker else 'scoreA'),clash_calls=clash,distance=value('distance'),clash_counter=value('choixCLING'))
        assert actual['health']==expected_health and actual['score']==expected_score,(edition,actual)
        assert actual['clash_calls']==actual['clash_counter']==int(block),(edition,actual)
        expected_state=(78+mirror if health==1 else (73 if reaction['next_state']==26 else 69)+2*mirror) if hit else states[mirror]+int(target=='high_late' and target_age>=14)
        assert actual['state']==expected_state,(edition,actual,expected_state)
        if not hit:
         assert value('reftempsB' if victim else 'reftemps')==1000-target_age,(edition,actual)
        results.append(actual);api.command('STEP_INTO');api.command(f'RUN_TO {sym["BarbarianTick"]//2}');api.wait()
   print(edition,target,'PASS',flush=True)
  (out/'cases.json').write_text(json.dumps(results,indent=2)+'\n');reports.append(dict(edition=edition,sha256=hashlib.sha256(rom).hexdigest(),cases=len(results)));print(edition,len(results),'PASS',flush=True)
 finally:
  if api:api.close()
  proc.terminate();proc.wait(timeout=10)
(args.output/'results.json').write_text(json.dumps(reports,indent=2)+'\n')
