"""Exercise complete SPI HUD rows at meter/health boundaries for both rivals."""
import hashlib,json,os,shutil,socket,struct,subprocess,time
from pathlib import Path
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
from emulator_api import Api
from walk_reference import unpack
from hud_assets import fill
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'hud';D.mkdir(exist_ok=True);shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
m=json.loads((O/'assets.json').read_text());p=(O/'WALK.DAT').read_bytes();sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=None;api=None;report=dict(passed=False);count=0
try:
 proc=subprocess.Popen([str(O/'cuzebox.exe'),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api;api.combat_boot(sym)
 def run(label):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
 def write(name,data):api.command(f'WRITE_MEM SRAM {sym[name]&4095} '+' '.join(map(str,data)))
 api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
 for opponent in (0,):
  for hp in (144,72,1,0):
   for level in (0,48,96,144):
    run('GameSnapshot');write('presentation_mode',[1]);write('presentation_mask',[3]);write('presentation_wait',[255,255]);write('game_opponent',[opponent])
    raw=bytearray(137);wins=(int(hp==72),int(hp==0)*2)
    for i in (0,1):struct.pack_into('<h8B',raw,i*10,64 if not i else 160,0,0,i,hp if not i else 144-hp,0,0,0,wins[i])
    raw[135:137]=bytes((level,144-level));write('game_seconds',[(hp+level)%100]);write('game',raw);write('hud_opponent',[255]);run('walk_presented')
    a=m['names_offset'];template=unpack(p[a:a+1280],160).copy()
    a=m['names_offset']+(opponent+1)*1280;template[:,80:]=unpack(p[a:a+1280],160)[:,80:]
    expected=fill(template,(hp,144-hp),(level,144-level),wins,m['hud_colors'],int.from_bytes(api.memory('SRAM',sym['hud_seconds'],1),'little'))
    actual=api.memory('SPIRAM',m['hud_offset'],1280)
    assert actual[:480]==bytes(((expected[:6,::2]<<4)|expected[:6,1::2]).ravel()),(opponent,hp,level)
    count+=1
 # Fixed values must propagate one widget per snapshot, without refreshing
 # the other widgets early; screen-entry tests above exercise immediate fill.
 cached=[144,144,0,0];wanted=[72,36,48,96]
 for phase in range(4):
  run('GameSnapshot');write('hud_opponent',[0]);write('hud_phase',[phase])
  write('hud_hp',cached[:2]);write('hud_super',cached[2:]);write('hud_pending',[0,0]);write('hud_sides',[0])
  raw[5]=wanted[0];raw[15]=wanted[1];raw[135:137]=bytes(wanted[2:]);write('game',raw)
  run('Poses');cached[phase]=wanted[phase]
  assert list(api.memory('SRAM',sym['hud_hp'],2)+api.memory('SRAM',sym['hud_super'],2))==cached,('HUD cadence',phase)
  assert int.from_bytes(api.memory('SRAM',sym['hud_pending'],2),'little')==(0x7 if phase<2 else 0x30)
  assert api.memory('SRAM',sym['hud_sides'],1)==bytes([1<<(phase&1)])
  run('walk_presented')
 for name in ('walk_missed','audio_music_underruns','audio_sfx_underruns'):
  assert api.memory('SRAM',sym[name],1)==b'\0',name
 queue=api.memory('SRAM',sym['input_queue'],20);assert queue[18]==0
 report.update(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),cases=count,hud_phases=4,hud_lines=6,input_queue_peak=queue[19],audio_underruns=0,missed_spi_deadlines=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'hud-checks.json').write_text(json.dumps(report,indent=2))
print(report)
