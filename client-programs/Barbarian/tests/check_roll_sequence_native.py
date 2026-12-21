"""Follow full roll sequences through publication, separation and queued reactions."""
from pathlib import Path
import argparse,hashlib,json,os,re,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);p.add_argument('--audit',action='store_true');args=p.parse_args();args.output.mkdir(parents=True,exist_ok=True)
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
    for health in [1,12]:
     right=attacker==mirror;victim=1-attacker;ax=15 if right else 25;vx=20
     values=dict(frame=1000,temps=999,chrono=999,partie=2,jeu=1,sens=9 if mirror else 6,
      xA=ax if attacker==0 else vx,xB=ax if attacker==1 else vx,vieA=health,vieB=health,
      joueurA=32+2*mirror if attacker==0 else mirror,joueurB=32+2*mirror if attacker==1 else mirror,
      Aoccupe=1 if attacker==0 else 0,Boccupe=1 if attacker==1 else 0,reftemps=1000,reftempsB=1000,
      xAttA=ax if attacker==0 else vx,xAttB=ax if attacker==1 else vx,yAttA=14,yAttB=14,
      yFA=15,yFB=15,yTA=16,yTB=16,yMA=18,yMB=18,yGA=20,yGB=20,
      levier1=5,levier2=5,lancerfin=1,chronometre=45,xSPRt=400)
     for actor in 'AB':
      for k in 'FTMG':values['x'+k+actor]=values['x'+actor]+(4 if (actor=='A')==bool(not mirror) else 0)
     data=bytearray(size)
     for k,v in values.items():at,n=fields[k];data[at:at+n]=(v&((1<<(8*n))-1)).to_bytes(n,'little')
     api.command(f'WRITE_MEM SRAM {sym["barb"]&4095} '+' '.join(map(str,data)))
     trace=[]
     for tick in range(40):
      api.command(f'RUN_TO {sym["BarbarianPostDisplayLogic"]//2}');api.wait();data=api.memory('SRAM',sym['barb'],size)
      def value(k):at,n=fields[k];return int.from_bytes(data[at:at+n],'little',signed=True)
      sample={k:value(k) for k in ['temps','xA','xB','xAttA','xAttB','joueurA','joueurB','spriteA','spriteB','vieA','vieB','scoreA','scoreB','reftemps','reftempsB']};trace.append(sample)
      assert sample['vieA']==sample['vieB']==health and sample['scoreA']==sample['scoreB']==0
      api.command('STEP_INTO');api.command(f'RUN_TO {sym["BarbarianTick"]//2}');api.wait()
     key='joueurB' if victim else 'joueurA';first=next((i for i,r in enumerate(trace) if r[key]==73+2*mirror),None)
     print(edition,attacker,mirror,health,'first recovery',first,flush=True)
     if not args.audit:
      expected=7 if attacker==0 else 8
      assert first==expected,(edition,attacker,mirror,trace)
      if attacker==1:assert trace[7][key]==72+2*mirror
      ref='reftempsB' if victim else 'reftemps'
      assert all(r[ref]==1000+expected for r in trace[expected:expected+28]),trace
      assert trace[expected+28][key]==mirror,trace

     results.append(dict(attacker=attacker,mirror=mirror,initial_health=health,first_recovery=first,trace=trace))
  (out/'cases.json').write_text(json.dumps(results,indent=2)+'\n');reports.append(dict(edition=edition,sha256=hashlib.sha256(rom).hexdigest(),cases=len(results)));print(edition,len(results),'PASS',flush=True)
 finally:
  if api:api.close()
  proc.terminate();proc.wait(timeout=10)
(args.output/'results.json').write_text(json.dumps(reports,indent=2)+'\n')
