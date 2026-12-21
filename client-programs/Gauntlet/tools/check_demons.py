"""AVR regression: held fire, overlapping ghosts and demon projectiles."""
import json,socket,struct,subprocess,time,shutil
from PIL import Image
from check_emulator import Api,ROOT,OUT

def main():
 d=ROOT/'build/demons-check';d.mkdir(exist_ok=True)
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
  # Held fire prevents translation on both controllers, including all classes.
  for hero in range(4):
   fixture(0x12,1);put('SPIRAM',off['LEVEL_OCCUPANCY'],bytes(3840));write('monster_active',0)
   put('SRAM',sym['active_bits']&4095,bytes(16));write('player_class',hero);write('player_count',2)
   put('SRAM',sym['other']&4095,struct.pack('<7H15B',200,80,777,0,0,0,0,25,10,0,0,0,0,0,0,0,0,0,0,0,0,hero))
   api.command('SET_INPUT 1 384 100')
   for _ in range(12):step(384)
   first=read('player_px',2);second=api.memory('SRAM',sym['other']&4095,4)
   for _ in range(12):step(384)
   assert read('player_px',2)==first and api.memory('SRAM',sym['other']&4095,4)==second
   api.command('SET_INPUT 1 0 100')
  report['held_fire_stops_both_players_all_classes']=True
  for hero,name in enumerate(('hurt_warrior','hurt_valkyrie','hurt','hurt')):
   fixture(0x12,1);write('player_class',hero);write('monster_work_limit',2);step()
   assert read('SpeechEnabled')==1 and sym['speech_'+name]<=read('SpeechPosition',2)<sym['speech_'+name]+100
   fixture(0x12,1);write('player_class',hero);write('player_health',1001,2);write('monster_work_limit',2);step()
   assert not read('SpeechEnabled')
  report['original_hurt_voice_health_rule_and_classes']=True
  for release in (False,True):
   fixture(0x12,1)
   # Keep the player's only arrow elsewhere while a ghost gets underneath.
   put('SRAM',sym['shots']&4095,struct.pack('<HHBB',400,300,0,255))
   for _ in range(3):step(256|64)
   write('monster_work_limit',2)
   for _ in range(45):step(256|64)
   assert actor()[0:3]==(14,10,0x12),(actor(),read('player_px',2))
   assert read('player_health',2)==1000
   if release:
    for _ in range(22):step()
    assert not actor()[2] and read('player_health',2)==991
   else:
    put('SRAM',sym['shots']&4095,bytes(6))
    for _ in range(3):step(256|64)
    assert not actor()[2] and read('player_health',2)==1000
  report['ghost_overlap_release_and_next_shot']=True
  # Demons and their generators are resident in the actual level five pack.
  load();write('gauntlet_level_request',4);api.command('STEP_INTO');run('gauntlet_level_loaded');run('gauntlet_frame_ready')
  data=api.memory('SPIRAM',off['LEVEL_ACTORS'],1024)
  kinds=[data[i+2] for i in range(0,1024,8)]
  assert 0x14 in kinds
  next_pack=(OUT/'LVL005.DAT').read_bytes()
  assert any(next_pack[i+2] in (0x22,0x23,0x24) for i in range(96064,97088,8))
  assert 14 in api.memory('SPIRAM',126976,16)
  api.screenshot(d/'demons-level-five.png')
  report['level_five_demons_and_generator_art']=True
  fixture(0x14,3);write('player_px',256,2);write('player_x',32);write('monster_work_limit',2)
  live=0
  for _ in range(180):
   step();live=max(live,sum(api.memory('SPIRAM',120160+i*6+5,1)[0]>0 for i in range(4)))
  assert live and read('player_health',2)<1000,(live,read('player_health',2),actor())
  assert not read('s240_missed')
  report['demon_chase_fire_and_damage']=True
  # Four independent shots move every frame; walls and both players absorb hits.
  fixture(0x13,3);put('SPIRAM',off['LEVEL_OCCUPANCY'],bytes(3840));write('monster_active',0)
  put('SRAM',sym['active_bits']&4095,bytes(16))
  for i in range(4):put('SPIRAM',120160+i*6,struct.pack('<HHBB',220+i*8,120,0,91))
  frames=[]
  for _ in range(4):
   step();frames.append(api.memory('SPIRAM',120160,24));api.screenshot(d/f'fireballs-{read("monster_tick",2)&3}.png')
  assert all(struct.unpack_from('<H',frames[-1],i*6+2)[0]==128 for i in range(4))
  put('SPIRAM',off['LEVEL_BLOCKED']+16*64+27,b'\1');step()
  assert not api.memory('SPIRAM',120165,1)[0]
  assert not read('s240_missed')
  report['four_projectile_motion_and_wall_collision']=True
  # Freeze simulation to inspect each parity/priority phase on complete frames.
  for i in range(4):put('SPIRAM',120160+i*6,struct.pack('<HHBB',120+i*16,128,0,91))
  write('monster_paused',2)
  for phase in range(4):
   write('monster_tick',phase,2);api.frames(3);run('gauntlet_frame_ready')
   path=d/f'fireballs-visible-{phase}.png';api.screenshot(path)
   rendered=Image.open(path).convert('RGB')
   for i in range(4):
    color=rendered.getpixel((8+int(((121+i*16+.5)*6-2)*624/1440),37+126))
    assert (color==(218,36,0))==((i&1)==(phase&1)),(phase,i,color)
  report['red_projectile_parity_pixels']=16
  check_guard();report['stack_guard_untouched']=min(guard_samples);report['passed']=True
 finally:
  (d/'report.json').write_text(json.dumps(report,indent=2))
  if api:api.close()
  proc.terminate();proc.wait();log.close()
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()
