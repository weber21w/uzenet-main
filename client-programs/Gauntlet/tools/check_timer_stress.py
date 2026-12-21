"""AVR regression: two moving players, arrows and a fixed treasure timer."""
import json,socket,struct,subprocess,time,shutil,sys
from check_emulator import Api,ROOT,OUT

def main():
 wrapped='--wrap' in sys.argv
 d=ROOT/('build/wrapped-timer-stress-check' if wrapped else 'build/timer-stress-check');d.mkdir(exist_ok=True)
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
  classes=tuple(map(int,sys.argv[sys.argv.index('--classes')+1:sys.argv.index('--classes')+3])) if '--classes' in sys.argv else (3,3)
  assert len(classes)==2 and all(0<=c<4 for c in classes)
  report['classes']=classes
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  off=json.loads((OUT/'level1.json').read_text())['regions']
  off['LEVEL_INTERACTION']=11840
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def step(mask=0):
   api.command(f'SET_INPUT 0 {mask} 20');api.command('STEP_INTO');run('gauntlet_update_begin');begin=api.command('READ_REGS')['cycle'];run('gauntlet_monsters_end');middle=api.command('READ_REGS')['cycle'];run('PlayerSpritesDraw');draw=api.command('READ_REGS')['cycle'];run('gauntlet_frame_ready')
   report.setdefault('stage_cycles',[]).append([middle-begin,draw-middle,api.command('READ_REGS')['cycle']-draw])
   report.setdefault('update_cycles',[]).append(api.command('READ_REGS')['cycle']-begin)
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
   if classes!=(3,3):
    write('player_class',classes[0]);put('SRAM',sym['other']+28,bytes([classes[1]]))
    write('gauntlet_level_request',0);api.command('STEP_INTO');run('gauntlet_level_loaded');run('gauntlet_frame_ready')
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
  put('SRAM',sym['active_bits']&4095,bytes(16));write('monster_active',0)
  write('room_frames',1500,2);write('player_count',2)
  put('SRAM',sym['other']&4095,struct.pack('<7H14B',112,80,777,19,0,0,0,14,10,6,3,2,0,0,0,0,0,0,2,240,0))
  if wrapped:
   put('SPIRAM',off['LEVEL_NES_RAM']+0xc4,b'\x20')
   write('player_px',96,2);write('player_x',12);write('s240_x',496,2)
   put('SRAM',sym['other']&4095,struct.pack('<7H14B',96,80,777,19,0,496,0,12,10,6,3,2,0,0,0,0,0,0,2,240,0))
  for n in range(120):
   if '--fireballs' in sys.argv:
    for i in range(4):put('SPIRAM',120160+i*6,struct.pack('<HHBB',(read('s240_x',2)+180+i*8)&511,read('s240_y',2)+110,0,91))
   api.command(f'SET_INPUT 1 {(64 if n<40 else 80 if n<80 else 160)|(256 if n%12==0 else 0)} 20')
   step((128 if n<40 else 160 if n<80 else 80)|(256 if n%12==0 else 0))
   assert not read('s240_missed'),(n,read('s240_x',2),read('s240_y',2))
  # Decode the actual fixed HUD cache after inventory/health changes.
  font=api.memory('FLASH',sym['hud_font'],160);pairs=api.memory('FLASH',sym['hud_pair'],4)
  hud=api.memory('SRAM',sym['s240_hud_map'],31)
  health=read('player_health',2)%10000;treasure=read('player_treasure',2)%1000
  keys=read('player_keys');bombs=read('player_bombs')
  text=[13,health//1000,health//100%10,health//10%10,health%10,12,
        10,keys//10,keys%10,12,14,bombs//10,bombs%10,12,11,treasure//100,treasure//10%10,treasure%10]
  if read('player_notice'):text[6:18]=[15,16,17,16,15,12,18,19,12,0,read('player_rank')+1,12]
  text+= [12]*13
  for y in range(8):
   cache=api.memory('SRAM',sym['s240_cache']+y*256+26*4,56)
   for x,c in enumerate(text):
    slot=(hud[x]-96)//4-26
    expected=bytes(pairs[(font[c*8+y]>>(6-2*i))&3] for i in range(4))
    assert cache[slot*4:slot*4+4]==expected,('HUD pixels',x,y,c)
  report['hud_pixels_verified']=31*8*8
  # Compare reused descriptors against SPI attributes across the world seam.
  write('player_enabled',0);write('room_frames',0,2)
  api.command('SET_INPUT 1 0 1000')
  rows=struct.unpack_from('<25H',(OUT/'GAUNT128.UZE').read_bytes(),512+sym['s240_map_rows'])
  attr=api.memory('SPIRAM',7968,3840)
  positions=[(x&63,y) for bx,by in ((0,0),(32,34),(12,12),(62,12)) for x,y in ((bx,by),(bx+1,by),(bx+2,by+1),(bx+2,by+2),(bx+1,by+1),(bx,by))]
  for x,y in positions:
   write('s240_x',x*8,2);write('s240_y',y*8,2);step();step()
   attr=api.memory('SPIRAM',7968,3840)
   for r,address in enumerate(rows):
    actual=api.memory('SRAM',address,31)
    expected=bytes(((sym['s240_lut']>>8)&255)+(attr[min(59,y+r)*64+((x+c)&63)]&3) for c in range(31))
    assert actual==expected,(x,y,r,actual,expected)
  report['max_update_cycles']=max(report.pop('update_cycles'))
  report['fireballs']='--fireballs' in sys.argv
  report['wrapped_camera']=wrapped
  stages=report.pop('stage_cycles');report['max_stage_cycles']=[max(row[i] for row in stages) for i in range(3)]
  report['descriptor_positions_verified']=len(positions)
  check_guard();report['stack_guard_untouched']=min(guard_samples);report['passed']=True
 finally:
  (d/'report.json').write_text(json.dumps(report,indent=2))
  if api:api.close()
  proc.terminate();proc.wait();log.close()
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()

