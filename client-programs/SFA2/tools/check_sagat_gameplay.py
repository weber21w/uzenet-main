"""Live selected-Sagat CPU match: composition, audio, stack and update budget."""
import json,hashlib,os,shutil,socket,struct,subprocess,time
from pathlib import Path
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
from emulator_api import Api
from walk_reference import compose_stage,compose_actions,rgb_frame,unpack
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'sagat-gameplay';D.mkdir(exist_ok=True);shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
sym={p[-1]:int(p[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
meta=json.loads((O/'assets.json').read_text());pack=(O/'WALK.DAT').read_bytes()
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=None;api=None;report=dict(passed=False)
try:
 proc=subprocess.Popen([str(O/'cuzebox.exe'),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api;api.combat_boot(sym)
 def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 def write(n,v,offset=0):api.command(f'WRITE_MEM SRAM {(sym[n]+offset)&4095} {v}')
 api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait();assert not read('walk_error')
 guard=sym['__bss_end']&65535;api.command(f'WRITE_MEM SRAM {guard&4095} '+' '.join(['165']*128))
 api.command('SET_INPUT 0 136 5');api.command('STEP_INTO');api.frames(8);assert read('game_opponent')==1
 api.command('SET_INPUT 0 0 2');api.frames(4)
 cycles=[];poses=set();shots=0;damage=0;oldhp=(144,144);pictures=[]
 for scene in range(600):
  if scene%150==0:api.command(f'SET_INPUT 0 {[128,130,64,66][scene//150]} 150')
  api.command('STEP_INTO');api.command(f'RUN_TO {sym["walk_presented"]//2}');status=api.wait()
  state=list(api.memory('SRAM',sym['walk_shown'],6));actors=list(struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)))
  raw=api.memory('SRAM',sym['game'],137);hp=(raw[5],raw[15]);damage+=sum(a<b for a,b in zip(hp,oldhp));oldhp=hp
  poses.add(actors[1][0]);effects=list(struct.iter_unpack('<hBBBB',api.memory('SRAM',sym['walk_effects'],12)))
  shots+=bool(effects[1][1]);data=bytearray(pack)
  # HUD changes are verified against the selected name strip independently.
  data[meta['hud_offset']:meta['hud_offset']+2560]=api.memory('SPIRAM',meta['hud_offset'],2560)
  if scene>12:
   from hud_assets import fill
   template=unpack(pack[meta['names_offset']+1280:meta['names_offset']+2560],160)
   g=api.memory('SRAM',sym['game'],137)
   hud=fill(template,[g[5],g[15]],g[135:137],[g[9],g[19]],meta['hud_colors'])
   assert data[meta['hud_offset']:meta['hud_offset']+1280]==bytes(((hud[:,::2]<<4)|hud[:,1::2]).ravel())
  expected_state=state[:]
  if read('super_bg'):
   offset=meta['super_background_offset'];data[(16+meta['hud_top']*200):25616]=pack[offset+(meta['hud_top']*200):offset+25600];
  for owner,(x,w,skip,face,top) in enumerate(effects):
   if not w:continue
   offset=(meta['sagat_projectile_offset'] if owner else meta['projectile']['offset'])+face*192
   a=unpack(pack[offset:offset+192],24)[:,skip:skip+w];address=len(data);data.extend(bytes(((a[:,::2]<<4)|a[:,1::2]).ravel()));actors.append((address,w,16,x-state[5],top))
  expected=compose_stage(data,expected_state,actors)
  assert api.memory('SPIRAM',read('walk_front',2)*65536,25600)==expected,scene
  assert not read('walk_missed') and not read('audio_music_underruns') and not read('audio_sfx_underruns'),scene
  cycles.append(api.command('READ_REGS')['cycle'])
  if scene%10==0:pictures.append(rgb_frame(data,compose_actions(data,expected_state,actors)).resize((640,512)))
  if scene%100==0:print('Sagat match scene',scene,flush=True)
 assert len(poses)>8 and damage and shots,(len(poses),damage,shots)
 free=next((i for i,b in enumerate(api.memory('SRAM',guard,128)) if b!=165),128);assert free>=32
 queue=api.memory('SRAM',sym['input_queue'],20);assert not queue[18]
 pictures[0].save(O/'sagat-gameplay.gif',save_all=True,append_images=pictures[1:],duration=180,loop=0)
 pictures[12].save(O/'sagat-gameplay.png')
 report.update(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),scenes=600,poses_seen=len(poses),damage_events=damage,projectile_scenes=shots,stack_guard_bytes=free,input_queue_peak=queue[19],input_queue_overruns=queue[18],scene_updates_per_second=28636360*len(cycles[2:])/(cycles[-1]-cycles[1]),missed_spi_deadlines=read('walk_missed'),music_underruns=read('audio_music_underruns'),sfx_underruns=read('audio_sfx_underruns'))
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'sagat-gameplay-checks.json').write_text(json.dumps(report,indent=2))
print(report)

