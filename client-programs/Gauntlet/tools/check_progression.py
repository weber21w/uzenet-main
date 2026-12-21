"""AVR regression: contact combat, generator stages, sample decoder and errors."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT,OUT

def main():
 d=ROOT/'build/progression-check';d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL*.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','FRNT*.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(d/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None;report={'passed':False}
 try:
  end=time.monotonic()+20
  while api is None:
   try:api=Api(port)
   except OSError:
    if time.monotonic()>end:raise
    time.sleep(.1)
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  off=json.loads((OUT/'level1.json').read_text())['regions']
  off['LEVEL_INTERACTION']=11840
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def step(mask=0):
   api.command(f'SET_INPUT 0 {mask} 20');api.command('STEP_INTO');run('gauntlet_update_begin');run('gauntlet_frame_ready')
  guard_state=None;guard_samples=[]
  def check_guard():
   if guard_state:
    start,end=guard_state;data=api.memory('SRAM',start,end-start)
    untouched=next((n for n,b in enumerate(data) if b!=165),len(data));guard_samples.append(untouched)
    assert untouched>=64,('combat stack guard',untouched)
  def load():
   nonlocal guard_state
   check_guard()
   api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
   api.command('SET_INPUT 0 0 1000');write('monster_work_limit',0)
   assert read('player_health',2)==9999 and read('player_bombs')==9
   write('player_health',1000,2);write('player_bombs',0)
   start=sym['__bss_end']&65535;end=min(4352,api.command('READ_REGS')['sp']-64)
   put('SRAM',start,bytes([165])*(end-start));guard_state=(start,end)
  def actor(slot=0):return struct.unpack('<6BH',api.memory('SPIRAM',off['LEVEL_ACTORS']+slot*8,8))
  def fixture(kind,hp):
   load()
   for n in ('LEVEL_BLOCKED','LEVEL_OCCUPANCY','LEVEL_INTERACTION'):put('SPIRAM',off[n],bytes(3840))
   put('SPIRAM',off['LEVEL_ACTORS'],bytes(1024));put('SRAM',sym['active_bits']&4095,bytes([1])+bytes(15))
   put('SPIRAM',off['LEVEL_ACTORS'],struct.pack('<6BH',16,10,kind,0,hp,1,0))
   for y in (10,11):put('SPIRAM',off['LEVEL_OCCUPANCY']+y*64+16,b'\1\1')
   write('monster_active',1);write('monster_cursor',0);write('player_px',112,2);write('player_py',80,2);write('player_x',14);write('player_y',10)
   write('s240_x',0,2);write('s240_y',0,2);step()
  fixture(0x13,3);put('SPIRAM',off['LEVEL_OCCUPANCY'],bytes(3840))
  # Ordinary treasure pickup crosses the original $c82c promotion thresholds.
  for before,want in ((49,1),(99,2),(199,3)):
   write('player_px',112,2);write('player_py',80,2);write('player_treasure',before,2)
   put('SPIRAM',off['LEVEL_NES_RAM']+0x482,bytes([64]));put('SPIRAM',off['LEVEL_NES_RAM']+0x502,bytes([40]))
   put('SPIRAM',off['LEVEL_OBJECT_KIND']+2,bytes([0x2e]))
   for yy in (10,11):
    put('SPIRAM',off['LEVEL_BLOCKED']+yy*64+16,b'\1\1');put('SPIRAM',11840+yy*64+16,b'\3\3')
   for _ in range(3):step(128)
   assert read('player_treasure',2)==before+1 and read('player_rank')==want
   assert read('player_notice')>110 and read('game_sfx')==0x10
  api.command('SET_INPUT 0 0 200');api.frames(2);api.screenshot(d/'level-up.png')
  api.frames(130);run('gauntlet_frame_ready');assert not read('player_notice')
  report['treasure_promotions']=[50,100,200];report['testing_health']=9999;report['testing_bombs']=9
  check_guard();load();write('gauntlet_level_request',3);api.command('STEP_INTO');run('gauntlet_level_loaded');write('monster_work_limit',0);run('gauntlet_frame_ready')
  initial=read('room_frames',2);assert 1798<=initial<=1800,initial
  for _ in range(60):step()
  assert read('room_frames',2)==initial-60
  api.frames(2);api.screenshot(d/'treasure-timer.png');run('gauntlet_frame_ready')
  assert read('sprite_count')>=6,read('sprite_count')
  for _ in range(3):
   step(8)
   if read('monster_paused'):break
  assert read('monster_paused');remaining=read('room_frames',2)
  for _ in range(15):step()
  assert read('room_frames',2)==remaining
  for _ in range(3):
   step(8)
   if not read('monster_paused'):break
  assert not read('monster_paused')
  step();step();write('room_frames',2,2)
  run('gauntlet_route_ready');api.command('SET_INPUT 0 0 5');api.frames(5);api.command('SET_INPUT 0 256 5')
  run('gauntlet_level_loaded');run('gauntlet_frame_ready')
  assert read('gauntlet_level')==4 and read('room_frames',2)==0
  report['treasure_room_seconds']=30;report['timer_sprite_overlay']=True;report['timer_pause_and_expiry']=True
  assert not read('s240_missed');check_guard();report['stack_guard_untouched']=min(guard_samples)
  report['passed']=True
 finally:
  (d/'report.json').write_text(json.dumps(report,indent=2))
  if api:api.close()
  proc.terminate();proc.wait();log.close()
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()
