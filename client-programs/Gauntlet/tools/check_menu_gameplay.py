"""AVR regression: contact combat, generator stages, sample decoder and errors."""
from level_pack import read_level_pack
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT,OUT

def main():
 d=ROOT/'build/menu-gameplay-check';d.mkdir(exist_ok=True)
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
  sym.update({'speech_'+c['name']:c['address']&65535 for c in json.loads((ROOT/'build/speech-export.json').read_text())})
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

  load()
  # Separate pause screen, both live stat panels, and exact world preservation.
  write('player_count',2);write('player_health',4321,2);write('player_treasure',123,2);write('player_keys',7);write('player_bombs',9)
  put('SRAM',sym['other'],struct.pack('<7H15B',80,80,8765,42,0,0,0,10,10,0,3,4,0,0,0,0,0,0,0,0,0,1))
  api.command('SET_INPUT 0 8 5');api.frames(8);api.command('SET_INPUT 0 0 8');api.frames(8);run('gauntlet_frame_ready')
  assert read('monster_paused') and read('hud_valid')==128 and not read('s240_error')
  print('pause guard',guard_state,read('previous',2),api.command('READ_REGS')['sp'],flush=True);check_guard()
  api.command('SET_INPUT 0 0 1000')
  tick=read('monster_tick',2);music=read('game_music_frames',2)
  world=api.memory('SPIRAM',0,127257)
  api.frames(120);run('gauntlet_frame_ready');api.screenshot(d/'pause-two-players.png')
  assert read('monster_tick',2)==tick and read('game_music_frames',2)==music,('pause clocks',tick,read('monster_tick',2),music,read('game_music_frames',2),read('monster_paused'),read('hud_valid'))
  assert api.memory('SPIRAM',0,127257)==world
  import re
  digits=list(map(int,re.search(r'\{([^}]+)',(ROOT/'pause_data.h').read_text()).group(1).split(',')))
  def pause_number(x,y):
   a=(sym['s240_workspace']+(y//3)*256+(y%3)*31+x-3)&4095
   return int(''.join(str(digits.index(v)) if v in digits else ' ' for v in api.memory('SRAM',a,4)))
  assert [pause_number(x,y) for x,y in ((12,10),(12,11),(12,13),(12,14),(25,10),(25,11),(25,13),(25,14))]==[123,4321,7,9,42,8765,3,4]
  for _ in range(3):step()
  api.command('SET_INPUT 0 8 5');api.frames(8);api.command('SET_INPUT 0 0 8');api.frames(8);run('gauntlet_frame_ready')
  assert not read('monster_paused') and read('hud_valid')==1
  api.frames(10);run('gauntlet_frame_ready');assert not read('s240_missed')
  check_guard();report['pause_preserves_world_and_two_player_stats']=True
  # A real level's exported stun tile must be interactive.
  levels=json.loads((OUT/'levels.json').read_text())
  found=[]
  for level in range(100):
   pack=read_level_pack((OUT/f'LVL{level:03}.DAT'))
   for slot,kind in enumerate(pack[15808:15936]):
    if kind==1:
     x=pack[off['LEVEL_NES_RAM']+0x480+slot]//4;y=pack[off['LEVEL_NES_RAM']+0x500+slot]//4
     assert pack[11840+y*64+x]==slot+1;found.append((level,slot,x,y))
  assert found
  fixture(0x13,3)
  put('SPIRAM',off['LEVEL_OCCUPANCY'],bytes(3840));write('monster_active',0)
  slot=2;put('SPIRAM',15808+slot,b'\1')
  put('SPIRAM',off['LEVEL_NES_RAM']+0x480+slot,bytes([64]));put('SPIRAM',off['LEVEL_NES_RAM']+0x500+slot,bytes([40]))
  for y in (10,11):
   put('SPIRAM',off['LEVEL_BLOCKED']+y*64+16,b'\1\1');put('SPIRAM',11840+y*64+16,b'\3\3')
  for _ in range(3):
   step(128)
   if read('player_attack')&128:break
  assert read('player_attack')==248 and api.memory('SPIRAM',15810,1)==b'\0'
  assert read('game_sfx')==0x24
  x=read('player_px',2);write('player_bombs',2)
  for _ in range(119):
   step(128|1);assert read('player_px',2)==x and read('player_bombs')==2
  step(128);assert read('player_px',2)>x
  report['stun_ticks']=120;report['exported_stun_tiles']=len(found)
  # NES clears stun on return from status, without running 120 world ticks.
  write('player_attack',248)
  api.command('SET_INPUT 0 8 5');api.frames(8);api.command('SET_INPUT 0 0 8');api.frames(8);run('gauntlet_frame_ready')
  assert read('monster_paused')==1 and read('player_attack')&128
  paused_tick=read('monster_tick',2)
  api.command('SET_INPUT 0 8 5');api.frames(8);api.command('SET_INPUT 0 0 8');api.frames(8);run('gauntlet_frame_ready')
  assert not read('monster_paused') and not (read('player_attack')&128)
  assert read('monster_tick',2)-paused_tick<120
  report['pause_clears_stun']=True
  # Actual level 3 Tee: all six changed NES tiles, including the wall above.
  load();write('gauntlet_level_request',2);step();run('gauntlet_frame_ready')
  write('monster_work_limit',0);write('player_px',96,2);write('player_py',48,2)
  write('player_x',12);write('player_y',6)
  assert api.memory('SPIRAM',off['LEVEL_BASE_MAP']+64+12,2)==bytes([7,8])
  for _ in range(100):step(256|16)
  assert api.memory('SPIRAM',15811,1)==b'\0'
  assert api.memory('SPIRAM',off['LEVEL_BASE_MAP']+64+12,2)==bytes([12,12])
  assert api.memory('SPIRAM',off['LEVEL_BASE_MAP']+12,2)==bytes([13,13])
  for y in (2,3):assert api.memory('SPIRAM',off['LEVEL_BASE_MAP']+y*64+12,2)==b'\0\0'
  assert not read('s240_missed')
  report['level_3_connected_wall']=True
  # Point-blank repeats are projectile-limited, with no artificial cooldown.
  fixture(0x13,3);put('SPIRAM',off['LEVEL_OCCUPANCY'],bytes(3840));write('monster_active',0)
  for y in (10,11):put('SPIRAM',off['LEVEL_BLOCKED']+y*64+16,b'\1\1')
  births=[];previous=0
  for i in range(64):
   step(256|128)
   n=read('player_shots',2)
   if n!=previous:births.append(i);previous=n
   assert read('player_px',2)==112 and read('player_pose')<16
   assert not api.memory('SRAM',(sym['shots']+11)&4095,1)[0]
  intervals=[b-a for a,b in zip(births,births[1:])]
  assert len(births)>=15 and max(intervals)<=4,(births,intervals)
  report['wall_repeat_intervals']=sorted(set(intervals))
  assert not read('s240_missed');check_guard();report['stack_guard_untouched']=min(guard_samples)
  # Food voice is selected in the acting player's class context.
  voices=[]
  for hero in range(4):
   fixture(0x13,3);write('player_class',hero)
   put('SPIRAM',off['LEVEL_OCCUPANCY'],bytes(3840));write('monster_active',0)
   put('SPIRAM',15810,b'\x31');put('SPIRAM',15938,b'\x64')
   put('SPIRAM',off['LEVEL_NES_RAM']+0x482,b'\x40');put('SPIRAM',off['LEVEL_NES_RAM']+0x502,b'\x28')
   for y in (10,11):
    put('SPIRAM',off['LEVEL_BLOCKED']+y*64+16,b'\1\1');put('SPIRAM',11840+y*64+16,b'\3\3')
   # The slower Warrior must reach the food with his center, not its edge.
   for _ in range(16):
    step(128)
    if read('SpeechEnabled'):break
   name='valkyrie' if hero==1 else 'food';position=read('SpeechPosition',2)
   assert sym['speech_'+name]<=position<sym['speech_'+name]+256,(hero,name,position)
   voices.append(name)
  report['food_voice_by_class']=voices
  report['passed']=True
 finally:
  (d/'report.json').write_text(json.dumps(report,indent=2))
  if api:api.close()
  proc.terminate();proc.wait();log.close()
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()
