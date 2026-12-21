"""Capture the combined menu and controlled ending portrait in the real AVR."""
from pathlib import Path
import hashlib,json,re,shutil,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1];out=R/'build/title-ending-preview';out.mkdir(exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
for name in ('BARBARIN.UZE','Barbarian.sym'):shutil.copyfile(R/'default'/name,out/name)
sym={p[-1]:int(p[0],16)&65535 for line in (out/'Barbarian.sym').read_text().splitlines() if len(p:=line.split())==3}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(out/'config.cfg').write_text('SpiRamPagesMode=3\nResidentBootloader=0\nFrameRateLimiter=0\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=subprocess.Popen([str(R.parent/'SFA2/default/cuzebox.exe'),'--headless','--paused','--config',str(out/'config.cfg'),
 '--api-port',str(port),str(out/'BARBARIN.UZE')],cwd=out,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
api=None
try:
 for _ in range(100):
  try:api=Api(port);break
  except OSError:time.sleep(.1)
 assert api
 def value(n):return api.memory('SRAM',sym[n],1)[0]
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 def tap(button):api.command(f'SET_INPUT 0 {button} 3');api.frames(20);api.command('SET_INPUT 0 0 1');api.frames(3)
 api.frames(600)
 assert value('barbFrontend')==2
 api.screenshot(out/'title-modes.png')
 tap(32);assert value('menuChoice')==1;api.screenshot(out/'title-versus.png')
 tap(16);tap(1);api.frames(90);assert value('barbFrontend')==0
 # Load the boss panorama through the real game loader, then isolate drawing.
 text=(R/'Barbarian.h').read_text();state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',text,re.S)[0]
 fields={};size=0
 for kind,name in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):
  count={'s8':1,'s16':2,'u16':2,'s32':4}[kind];fields[name]=(size,count);size+=count
 # Exercise the configured Y binding before controlled ending portraits.
 testing=json.loads((R/'default/sfa/build.json').read_text()).get('test_shortcut',False)
 tap(2);api.frames(90)
 actual=api.memory('SRAM',sym['barb']&4095,size)
 def field(name):
  offset,count=fields[name];return int.from_bytes(actual[offset:offset+count],'little')
 boss_state={n:field(n) for n in ('sorcier','IA','partie','jeu','GOTOU','xA','xB','demo')}
 if testing:
  assert field('sorcier')==1 and field('IA')==7 and field('partie')==1 and field('jeu')==1,boss_state
  assert value('barbScene')==5
  clean=api.memory('SPIRAM',27392,13696)
  api.command('WRITE_MEM SPIRAM 39737 51')
  tap(2);api.frames(90)
  assert value('barbScene')==5 and api.memory('SPIRAM',27392,13696)==clean,'Boss retry did not reload its clean stage'
 else:
  assert field('sorcier')==0 and field('IA')==0 and field('partie')==1 and value('barbFrontend')==0,boss_state
 api.screenshot(out/'boss-shortcut.png')
 def fixture(**changes):
  values=dict(frame=1000,temps=1000,reftemps=1000,reftempsB=1000,chrono=1000,
   GOTOU=101,partie=1,jeu=2,xA=20,xB=13,yFA=15,yFB=15,sens=6,
   joueurA=84,joueurB=85,spriteA=42,spriteB=57,Aoccupe=1,Boccupe=1,
   vieA=12,vieB=0,chronometre=45,xSPRt=321)
  values.update(changes);data=bytearray(size)
  for n,v in values.items():
   offset,count=fields[n];data[offset:offset+count]=v.to_bytes(count,'little',signed=v<0)
  api.command(f'WRITE_MEM SRAM {sym["barb"]&4095} '+' '.join(map(str,data)))
 run('BarbarianTick');fixture(GOTOU=8,decorS=5,jeu=1,joueurA=0,joueurB=0)
 run('BarbarianReadInput');run('BarbarianRenderFrame');fixture(sorcier=1)
 run('BarbarianReadInput');api.frames(4)
 api.screenshot(out/'ending-woman.png')
 run('BarbarianTick');fixture(jeu=0,joueurA=84,joueurB=0,xB=40,sorcier=1)
 run('BarbarianReadInput');api.frames(4)
 api.screenshot(out/'ending-loss.png')
 report=dict(rom_sha256=hashlib.sha256((out/'BARBARIN.UZE').read_bytes()).hexdigest(),
  initial_mode=2,direct_selection=True,offline_y_boss_shortcut=testing,release_y_stays_in_fight=not testing,controlled_ending_fixture=True,
  captures=['title-modes.png','title-versus.png','boss-shortcut.png','ending-woman.png','ending-loss.png'])
 (out/'capture.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
finally:
 if api:api.close()
 proc.terminate();proc.wait(timeout=10)
