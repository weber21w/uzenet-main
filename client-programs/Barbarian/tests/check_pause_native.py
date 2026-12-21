"""Drive the real AVR Back/Quit menu and verify its frozen framebuffer/state."""
from pathlib import Path
import argparse,hashlib,json,re,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser();parser.add_argument('--rom-dir',type=Path,default=R/'default')
parser.add_argument('--output-dir',type=Path,default=R/'build/pause-native')
parser.add_argument('--emulator',type=Path,default=(R.parent/'SFA2/default/cuzebox.exe' if sys.platform=='win32' else R/'build/network-emulator/cuzebox'))
args=parser.parse_args();romdir=args.rom_dir.resolve();out=args.output_dir.resolve();out.mkdir(exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
sym={v[-1]:int(v[0],16)&65535 for line in (romdir/'Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',(R/'Barbarian.h').read_text(),re.S)[0]
fields={};size=0
for kind,name in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):
 n={'s8':1,'s16':2,'u16':2,'s32':4}[kind];fields[name]=(size,n);size+=n
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(out/'config.cfg').write_text('SpiRamPagesMode=3\nResidentBootloader=0\nFrameRateLimiter=0\n')
startup=None
if sys.platform=='win32':
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--config',str(out/'config.cfg'),'--api-port',str(port),str(romdir/'BARBARIN.UZE')],cwd=out,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
api=None;report=dict(passed=False,rom_sha256=hashlib.sha256((romdir/'BARBARIN.UZE').read_bytes()).hexdigest())
try:
 for i in range(100):
  try:api=Api(port);break
  except OSError:time.sleep(.1)
 assert api
 def value(n,count=1):return int.from_bytes(api.memory('SRAM',sym[n],count),'little')
 def pad(n,buttons,fields=300):api.command(f'SET_INPUT {n} {buttons} {fields}')
 def tap(buttons,n=0):pad(n,0);api.frames(3);pad(n,buttons,3);api.frames(25)
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 def core():return api.memory('SRAM',sym['barb'],133)
 def spi(address,n=13696):return api.memory('SPIRAM',address,n)
 def write(address,v,n=1):api.command(f'WRITE_MEM SRAM {address&4095} '+' '.join(map(str,(v&((1<<(8*n))-1)).to_bytes(n,'little'))))
 def set_state(values):
  for name,v in values.items():at,n=fields[name];write(sym['barb']+at,v,n)
 def field(name):at,n=fields[name];return int.from_bytes(api.memory('SRAM',sym['barb']+at,n),'little')
 def cue():return [value('barbDeathBellFields'),value('barbDeathBellRings')]
 def seed_cue(remaining,rings):write(sym['barbDeathBellFields'],remaining);write(sym['barbDeathBellRings'],rings)
 api.command('SET_INPUT 1 16 2000');api.frames(600);api.command('SET_INPUT 1 0 1');tap(8);tap(1);api.frames(90)
 assert value('barbFrontend')==0
 run('BarbarianReadInput')
 # Reproduce cleanup: a headless opponent lies on the ground while the
 # goblin approaches. The death is old enough not to restart its cue.
 cleanup=dict(GOTOU=0,temps=226,reftemps=226,reftempsB=100,chrono=226,
  chronometre=45,entree=0,transition=0,sortieA=0,sortieB=0,tempsfini=0,
  joueurA=64,joueurB=80,spriteA=42,spriteB=54,vieA=12,vieB=0,
  xA=12,xB=21,yFA=15,yFB=15,sens=6,gnome=1,gnometire=0,xGNOME=3,numerognome=1)
 set_state(cleanup)
 api.frames(6);assert field('gnome')==1 and field('xGNOME')<field('xB')
 seed_cue(1,6);api.frames(2)
 assert cue()[1]==5 and value('spiram_adpcm_sfx_active',2),'Fixture did not start a bell'
 run('BarbarianReadInput');api.command(f'WRITE_MEM SRAM {sym["camera"]&4095} 27')
 pad(0,8);api.frames(30)
 assert value('barbFrontend')==7 and value('pauseState')==1 and value('menuChoice')==0
 frozen=core();frozen_front=value('back',2);image=spi(frozen_front);background=spi(27392);camera=value('camera');goblin_before=field('xGNOME')
 seed_cue(7,5);music_before=value('sidPackets',2)
 api.frames(120);assert core()==frozen and value('camera')==camera
 report['death_bell_pause']={'initial':[7,5],'after_120_fields':cue(),'goblin_frozen':True}
 assert cue()==[7,5],('Death bells advanced while paused',cue())
 assert not value('spiram_adpcm_sfx_active',2),'Pause scheduled another effect after the bell tail finished'
 assert value('sidPackets',2)!=music_before,'Music stopped during pause'
 assert spi(frozen_front)==image and spi(27392)==background
 api.screenshot(out/'pause-back.png')
 tap(32);assert value('menuChoice')==1 and value('pauseState')==2
 assert core()==frozen and spi(frozen_front)==image
 api.screenshot(out/'pause-quit.png')
 pad(0,2);api.frames(20)
 assert value('barbFrontend')==7 and value('pauseState')==3 and core()==frozen
 assert cue()==[7,5],'Resume release gate advanced the bell countdown'
 pad(0,0);run('FrontendPause');assert value('pauseState')==0
 api.command('STEP_OUT');api.wait()
 assert value('barbFrontend')==0 and value('front',2)==frozen_front
 assert core()==frozen and spi(frozen_front)==image and spi(27392)==background
 assert value('barbHudShown')==255
 assert api.memory('SRAM',sym['composeEnding']+(bool(value('back',2))),1)==b'\xff'
 api.frames(40);assert core()!=frozen
 assert field('xGNOME')>goblin_before,'Goblin did not resume its approach'
 assert cue()[1]==4,('Resume did not preserve the remaining bell delay',cue())
 report['death_bell_pause'].update(resume_rings=cue()[1],music_continues=True,release_gate_frozen=True,
  existing_bell_tail_finishes=True,goblin_resumes=True)
 assert spi(value('front',2)+5*107,107)==spi(27392+5*107,107),'Menu residue survived resume'
 tap(8);assert value('barbFrontend')==7
 tap(32);pad(0,1);api.frames(40);assert value('barbFrontend')==2
 assert cue()==[0,0],'Quit retained the previous death cue'
 after_quit=core();api.frames(30);assert core()==after_quit,'Held Quit started another game'
 pad(0,0);api.frames(3);tap(32);tap(1);api.frames(30)
 assert value('barbFrontend')==0
 run('BarbarianReadInput');set_state(cleanup);api.frames(6)
 pad(1,8);api.frames(30);assert value('pauseState')==129 and value('barbFrontend')==7
 seed_cue(1,2);api.frames(120);assert cue()==[1,2],'P2 pause advanced the bell countdown'
 frozen2=core();pad(1,0);api.frames(3);tap(32)
 assert value('pauseState')==129 and core()==frozen2,'Other player controlled pause'
 tap(32,1);assert value('pauseState')==130
 tap(16,1);assert value('pauseState')==129
 pad(1,1);api.frames(15);assert value('pauseState')==131 and value('barbFrontend')==7
 pad(1,0);api.frames(30);assert value('barbFrontend')==0
 assert cue()[1]==1,'P2 resume did not continue the remaining death cue'
 report['death_bell_pause'].update(p2_pause_frozen=True,p2_resume=True,quit_cancels=True)
 assert not value('walk_missed')
 report.update(passed=True,offline_state_frozen=True,exact_frame_restored=True,background_and_blood_preserved=True,
 camera_preserved=camera,release_gate=True,quit_to_modes=True,held_quit_consumed=True,p2_pause_owner=True,
 other_player_cannot_navigate=True,menu_buffer_repaired=True,raster_misses=0)
finally:
 (out/'results.json').write_text(json.dumps(report,indent=2)+'\n')
 if api:api.close()
 proc.terminate();proc.wait(timeout=10)
print(json.dumps(report))
