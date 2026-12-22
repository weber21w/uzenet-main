"""Actual ROM two-seat wave-20 attract play, exit, timeout and score isolation."""
from pathlib import Path
import argparse,hashlib,json,os,re,socket,subprocess,time
from emulator_api import Api
from stack_probe import StackProbe
from controller8 import kernel_buttons
from joust_ram_layout import RamLayout
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('emulator',type=Path);p.add_argument('--out',type=Path,required=True);p.add_argument('--build-dir',type=Path,default=ROOT/'default');p.add_argument('--stack-guard',type=int,default=48,choices=range(1,129));args=p.parse_args()
out=args.out.resolve();out.mkdir(parents=True,exist_ok=True)
rom=args.build_dir.resolve()/'JOUST78.UZE';cart=out/'JOUST78.UZE';cart.write_bytes(rom.read_bytes());original=hashlib.sha256(cart.read_bytes()).hexdigest()
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(rom.with_suffix('.elf'))],text=True).splitlines() if len(v:=line.split())==3}
layout=RamLayout.from_symbols(sym)
constants={n:int(v,16) for n,v in re.findall(r'#define (\w+) (0x[\dA-F]+)u',(ROOT/'include/joust7800_ram.h').read_text())}
config=out/'config.cfg';config.write_text('ResidentBootloader=1\nSpiRamPagesMode=3\nSdTimingPreset=3\nRenderPath=3\nAudioMasterVolume=0\n')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
log=(out/'emulator.log').open('w');process=subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--config',str(config),'--api-port',str(port),str(cart)],cwd=out,stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
a=None
try:
 for _ in range(150):
  try:a=Api(port,False);break
  except OSError:time.sleep(.1)
 assert a
 def mode():return a.memory('SRAM',sym['joust_frontend_mode'],1)[0]
 def snapshot():return a.memory('SRAM',sym['ram'],layout.size)
 def value(name,slot=0):return layout.read(snapshot(),constants[name]+slot)
 def write(name,v):
  data=bytearray(snapshot());layout.write(data,constants[name],v)
  a.command(f'WRITE_MEM SRAM {sym["ram"]&4095} '+' '.join(map(str,data)))
 def press(button,seat=0):
  a.command(f'SET_INPUT {seat} {kernel_buttons(button)} 4');a.frames(4);a.command(f'SET_INPUT {seat} 0 4');a.frames(4)
 probe=StackProbe(a,sym,args.stack_guard)
 a.frames(180);assert mode()==0,mode()
 eeprom=a.memory('EEPROM',0,2048)
 # Let both idle screens time out naturally, using real Frame/NMI pacing.
 for _ in range(120):
  a.frames(30)
  if mode()==5:break
 else:raise AssertionError(('No idle attract mode',mode()))
 assert value('DemoMode')==1 and value('PlayerCount')==1
 assert value('Level')==19 and value('LevelBCD')==0x20
 assert value('P0Lives')==4 and value('P1Lives')==4
 initial_enemies=value('EnemyBirdCount');assert 6<=initial_enemies<=8,initial_enemies
 assert value('EnemyBirdCount')==value('MaxActiveEnemyIndex')+1
 before=[(value('GameObjectXCoordHi',i),value('GameObjectYCoordHi',i)) for i in range(2)]
 a.command('SCANLINE_PROFILE ENABLE');peak_birds=0;positions=[set(),set()]
 for i in range(60):
  a.frames(8);data=snapshot()
  birds=sum(layout.read(data,constants['GameObjectState']+slot)!=0 for slot in range(10));peak_birds=max(peak_birds,birds)
  assert mode()==5,('Demo ended early',i,mode())
  if i==20:a.screenshot(out/'two-player-wave20.png')
  for seat in range(2):positions[seat].add((layout.read(data,constants['GameObjectXCoordHi']+seat),layout.read(data,constants['GameObjectYCoordHi']+seat)))
 after=[(value('GameObjectXCoordHi',i),value('GameObjectYCoordHi',i)) for i in range(2)]
 assert all(len(p)>2 for p in positions),(before,after,[len(p) for p in positions])
 assert peak_birds>=8,peak_birds
 rows=a.command('SCANLINE_PROFILE ROWS 20 184')['rows']
 deviation=max(abs(row['line_cycles']-1820) for row in rows if row['valid'] and row['line_cycles'])
 assert deviation<=6,deviation
 press(256,1);assert mode()==0 and value('DemoMode')==0
 assert a.memory('EEPROM',0,2048)==eeprom
 # A real new game must still start with one player on wave one.
 a.command(f'WRITE_MEM SRAM {sym["joust_title_option"]&4095} 0');press(256)
 assert mode()==2 and value('Level')==0 and value('LevelBCD')==1 and value('PlayerCount')==0 and value('DemoMode')==0
 press(4);assert mode()==0
 # Enter attract again, then verify its original timer-driven return.
 write('TimerLo',0);write('MenuResetTimer',value('TimerHi'))
 for _ in range(60):
  a.frames(4)
  if mode()==6:break
 else:raise AssertionError(('Second high-score timeout',mode()))
 write('TimerLo',0);write('MenuResetTimer',value('TimerHi'))
 for _ in range(30):
  a.frames(4)
  if mode()==5:break
 else:raise AssertionError(('Second demo did not start',mode()))
 for _ in range(60):
  a.frames(30)
  if mode()==0:break
 else:raise AssertionError('Attract timeout failed')
 assert value('DemoMode')==0 and not a.command('WATCH HIT').get('hit')
 assert hashlib.sha256(cart.read_bytes()).hexdigest()==original,'Attract changed SD score sectors'
 result=dict(rom_sha256=original,two_ai_players=True,wave=20,initial_enemies=initial_enemies,peak_birds=peak_birds,both_players_move=True,p2_button_exits=True,timed_exit=True,normal_game_starts_wave1=True,sd_untouched=True,eeprom_untouched=True,stack_guard=48,max_line_cycle_deviation=deviation,hardware_tested=False)
 result.update(probe.result())
 (out/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(result)
finally:
 if a:a.close()
 if process.poll() is None:
  process.terminate()
  try:process.wait(timeout=3)
  except subprocess.TimeoutExpired:process.kill()
 log.close()
