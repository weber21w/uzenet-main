"""Capture the combined menu and controlled ending portrait in the real AVR."""
from pathlib import Path
import hashlib,json,re,shutil,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1];out=R/'build/release-audit-20261029/bell-native';out.mkdir(exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
for name in ('BARBARIN.UZE','Barbarian.sym'):shutil.copyfile(R/'default'/name,out/name)
sym={p[-1]:int(p[0],16)&65535 for line in (out/'Barbarian.sym').read_text().splitlines() if len(p:=line.split())==3}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(out/'config.cfg').write_text('SpiRamPagesMode=8\nResidentBootloader=0\nFrameRateLimiter=0\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=subprocess.Popen([str(R.parent/'SFA2/default/cuzebox.exe'),'--headless','--paused','--config',str(out/'config.cfg'),
 '--api-port',str(port),str(out/'BARBARIN.UZE')],cwd=out,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
api=None
try:
 for _ in range(100):
  try:api=Api(port);break
  except OSError:time.sleep(.1)
 assert api
 api.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
 def value(n):return api.memory('SRAM',sym[n],1)[0]
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 def tap(button):api.command(f'SET_INPUT 0 {button} 3');api.frames(20);api.command('SET_INPUT 0 0 1');api.frames(3)
 api.frames(600)
 assert value('barbFrontend')==2
 api.screenshot(out/'title-modes.png')
 tap(32);assert value('menuChoice')==1;api.screenshot(out/'title-versus.png')
 tap(16);tap(1);api.frames(90);assert value('barbFrontend')==0
 state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',(R/'Barbarian.h').read_text(),re.S)[0]
 fields={};size=0
 for kind,name in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):
  count={'s8':1,'s16':2,'u16':2,'s32':4}[kind];fields[name]=(size,count);size+=count
 def read(data,name):
  off,n=fields[name];return int.from_bytes(data[off:off+n],'little')
 run('BarbarianTick');data=bytearray(size)
 values=dict(frame=1000,temps=1000,reftemps=1000,reftempsB=1000,chrono=1000,GOTOU=0,partie=1,jeu=1,
  xA=18,xB=22,yFA=15,yFB=15,sens=6,joueurA=0,joueurB=78,Aoccupe=0,Boccupe=1,
  vieA=12,vieB=0,chronometre=45,lancerfin=1,decapiteA=1,decapiteB=1,gnometire=1,randSeed=1234,xSPRt=321,
  xFA=22,xTA=22,xMA=22,xGA=22,xFB=22,xTB=22,xMB=22,xGB=22,
  yTA=16,yTB=16,yMA=18,yMB=18,yGA=20,yGB=20,yAttA=17,yAttB=17,xAttA=15,xAttB=27)
 for name,v in values.items():
  off,n=fields[name];data[off:off+n]=v.to_bytes(n,'little')
 api.command(f'WRITE_MEM SRAM {sym["barb"]&4095} '+' '.join(map(str,data)))
 run('AudioPlay');sample=api.command('READ_REGS')['regs'][22]
 assert sample==4,dict(sample=sample,state={n:read(api.memory('SRAM',sym['barb'],size),n) for n in ('joueurA','joueurB','temps','reftempsB','lancerfin','GOTOU')})
 api.command('STEP_OUT');api.wait();run('BarbarianReadInput')
 previous=value('barbDeathBellFields');assert 80<=previous<=86,previous
 left=value('barbDeathBellRings');assert left==8
 rings=[];drag=[];traces=[];initial_scene=value('barbScene')
 def bell_playing(active,starts):
  return any(active[i] and int.from_bytes(starts[i*2:i*2+2],'little')==0 for i in range(2))
 for field in range(1,1201):
  api.frames(1)
  names=[('barbDeathBellFields',1),('barbDeathBellRings',1),('barb',size),('barbScene',1),('spiram_adpcm_sfx_active',2),('barbAudioStarts',4)]
  rows=api.commands([f'READ_MEM SRAM {sym[n]&4095} {count}' for n,count in names])
  remaining,now,g,scene,active,starts=[bytes(row['values']) for row in rows]
  remaining=remaining[0];now=now[0];scene=scene[0];playing=bell_playing(active,starts)
  if now<left:
   assert left-now==1,(left,now)
   rings.append(field)
  if read(g,'gnome') and not read(g,'gnometire') and playing:drag.append(field)
  traces.append(dict(field=field,bell=remaining,rings_left=now,playing=playing,gnome=read(g,'gnome'),drag=read(g,'gnometire'),scene=scene))
  previous=remaining;left=now
  if drag and scene!=initial_scene:break
 (out/'trace.json').write_text(json.dumps(traces,indent=2)+'\n')
 assert len(rings)==8,rings
 expected=[77,83,86,86,86,86,86]
 assert all(abs(b-a-want)<=3 for a,b,want in zip(rings,rings[1:],expected)),rings
 assert drag,dict(message='No sounding bell during dragging',last=traces[-1])
 api.frames(90)
 # Exercise quit cancellation with a deliberately armed pending bell.
 tap(8);assert value('barbFrontend')==7,value('barbFrontend')
 api.command(f'WRITE_MEM SRAM {sym["barbDeathBellRings"]&4095} 8')
 api.command(f'WRITE_MEM SRAM {sym["barbDeathBellFields"]&4095} 1');api.frames(3)
 assert bell_playing(api.memory('SRAM',sym['spiram_adpcm_sfx_active'],2),api.memory('SRAM',sym['barbAudioStarts'],4))
 tap(32);assert value('menuChoice')==1,value('menuChoice')
 tap(1)
 assert value('barbFrontend')==2 and value('barbDeathBellFields')==0 and value('barbDeathBellRings')==0
 api.frames(90);assert value('barbDeathBellFields')==0
 report=dict(passed=True,rom_sha256=hashlib.sha256((out/'BARBARIN.UZE').read_bytes()).hexdigest(),
  source_driven_ko_cue=True,eight_chimes=True,rings_at_fields=rings,intervals=[b-a for a,b in zip(rings,rings[1:])],
  delayed_first_ring=True,last_chime_overlaps_early_body_drag=True,quit_stops_bell=True,traces=traces)
 (out/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='traces'}))
finally:
 if api:api.close()
 proc.terminate();proc.wait(timeout=10)
