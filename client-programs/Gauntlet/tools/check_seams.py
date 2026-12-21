"""AVR regression: wrapped player collision and camera handoff at horizontal world seams."""
import json,socket,struct,subprocess,time,shutil
from PIL import Image
from check_emulator import Api,ROOT,OUT

def main():
 d=ROOT/'build/seam-check';d.mkdir(exist_ok=True)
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


  load();write('gauntlet_level_request',8);step();run('gauntlet_frame_ready');write('monster_work_limit',0)
  def place(x):
   for _ in range(3):step()
   write('player_px',x,2);write('player_py',368,2);write('player_x',x//8);write('player_y',46)
   write('s240_x',0 if x<256 else 272,2);write('s240_y',280,2);step()
  place(3)
  for _ in range(12):
   step(64)
   if read('player_px',2)>480:break
  assert read('player_px',2)>480 and read('s240_x',2)==272,(read('player_px',2),read('s240_x',2))
  report['left_seam_traversed']=True
  for _ in range(12):
   step(128)
   if read("player_px",2)<16:break
  assert read('player_px',2)<16 and read('s240_x',2)==0,(read('player_px',2),read('s240_x',2))
  report['right_seam_traversed']=True
  # Seam collision still respects an obstacle on the opposite edge.
  place(0)
  for y in (46,47):put('SPIRAM',off['LEVEL_BLOCKED']+y*64+63,b'\1')
  for _ in range(4):step(64)
  assert read('player_px',2)==0
  report['opposite_edge_wall_blocks']=True
  # A collectible straddling the queried cells is consumed with its correct ID.
  slot=100;put('SPIRAM',15808+slot,b'\x35')
  put('SPIRAM',off['LEVEL_NES_RAM']+0x480+slot,bytes([248]));put('SPIRAM',off['LEVEL_NES_RAM']+0x500+slot,bytes([184]))
  for y in (46,47):
   put('SPIRAM',off['LEVEL_BLOCKED']+y*64+62,b'\1\1');put('SPIRAM',11840+y*64+62,bytes([slot+1])*2)
  keys=read('player_keys')
  for _ in range(6):step(64)
  assert read('player_keys')==keys+1 and read('player_px',2)>480
  assert not read('s240_missed') and not read('s240_error')
  report['opposite_edge_pickup']=True
  write('player_count',2)
  put('SRAM',sym['other'],struct.pack('<7H15B',200,368,1000,0,0,88,280,25,46,0,0,0,0,0,0,0,0,0,0,0,0,3))
  place(0)
  for _ in range(12):
   step(64)
   if read('player_px',2)>480:break
  assert read('s240_x',2)==272 and int.from_bytes(api.memory('SRAM',sym['other']+10,2),'little')==88
  assert not read('s240_missed')
  report['independent_coop_camera_handoff']=True
  api.frames(3);run('gauntlet_frame_ready');api.screenshot(d/'across-seam.png')
  check_guard();report['stack_guard_untouched']=min(guard_samples);report['passed']=True
 finally:
  (d/'report.json').write_text(json.dumps(report,indent=2))
  if api:api.close()
  proc.terminate();proc.wait();log.close()
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()
