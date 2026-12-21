"""Controller-driven seam traversal, independent cameras, HUD and pause on the AVR."""
import json,socket,subprocess,shutil,time,struct
from PIL import Image
from check_emulator import Api,ROOT,OUT

def main():
 d=ROOT/'build/wrap-gameplay-check';d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL000.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(d/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None;report={'passed':False,'runs':[],'pixel_views':[]}
 try:
  for _ in range(100):
   try:api=Api(port);break
   except OSError:time.sleep(.1)
  assert api
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  regions=json.loads((OUT/'level1.json').read_text())['regions']
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n],z),'little')
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {a+i} '+' '.join(map(str,data[i:i+128])))
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait();return api.command('READ_REGS')['cycle']
  def step(mask=0):
   api.command(f'SET_INPUT 0 {mask} 1000');api.command('STEP_INTO');begin=run('gauntlet_update_begin');end=run('gauntlet_frame_ready')
   assert not read('s240_missed'),('missed frame',read('s240_x',2))
   return end-begin
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_level_loaded');write('monster_paused',2);run('gauntlet_frame_ready')
  for name in ('LEVEL_BLOCKED','LEVEL_OCCUPANCY'):put('SPIRAM',regions[name],bytes(3840))
  put('SPIRAM',11840,bytes(3840));put('SPIRAM',regions['LEVEL_ACTORS'],bytes(1024))
  put('SRAM',sym['active_bits']&4095,bytes(16));write('monster_active',0);write('monster_work_limit',0);write('monster_paused',0)
  write('player_py',160,2);write('player_y',20);write('s240_y',72,2)
  put('SPIRAM',regions['LEVEL_NES_RAM']+0xc4,b'\0')
  for px,cx in ((16,0),(480,272)):
   write('player_px',px,2);write('player_x',px>>3);write('s240_x',cx,2)
   step();assert read('s240_x',2)==cx
  report['nonwrapping_camera_bounds']=True
  put('SPIRAM',regions['LEVEL_NES_RAM']+0xc4,b'\x20') # explicitly wrapping room
  expected=(OUT/'expected.dac').read_bytes()
  def pixels():
   write('monster_paused',2);step();api.frames(3);run('gauntlet_frame_ready')
   cx,cy=read('s240_x',2),read('s240_y',2)
   addresses=struct.unpack('<25H',api.memory('FLASH',sym['s240_map_rows'],50))
   rows=[api.memory('SRAM',a,31) for a in addresses]
   hud=api.memory('SRAM',sym['s240_hud_map'],31);lut=api.memory('SRAM',sym['s240_pair_lut'],257)
   cache=api.memory('SRAM',sym['s240_cache'],1952)
   path=d/f'camera-{cx}.bmp';api.screenshot(path);im=Image.open(path).convert('RGB');bad=0
   for y in range(192):
    for x in range(240):
     wx,wy=(cx+x)&511,cy+y
     descriptor=hud[x>>3] if y<8 else rows[(wy>>3)-(cy>>3)][((cx&7)+x)>>3]
     if descriptor>=96:
      fx,fy=(x&7,y) if y<8 else (wx&7,wy&7)
      pair=cache[fy*256+descriptor-96+(fx>>1)];c=lut[pair+(fx&1)]
     else:c=expected[wy*512+wx]
     want=((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85)
     bad+=im.getpixel((8+int(((x+.5)*6-2)*624/1440),37+y))!=want
   report['pixel_views'].append({'camera':cx,'bad':bad});assert not bad,report['pixel_views'][-1]
   write('monster_paused',0)
  for cx,direction in ((268,128),(500,128),(4,64),(278,64),(388,128),(404,64)):
   px=(cx+112)&511;write('player_px',px,2);write('player_x',px>>3);write('s240_x',cx,2)
   write('cached_x',255);write('player_health',9999,2);step()
   old=read('s240_x',2);positions=[];players=[px];cycles=[]
   for n in range(16):
    cycles.append(step(direction));camera=read('s240_x',2);delta=((camera-old+256)&511)-256
    assert abs(delta)<=3,('camera jump',old,camera)
    positions.append(camera);players.append(read('player_px',2));old=camera
    if cx in (388,404) and n in (3,5):pixels()
   if cx in (268,278):assert any(x>272 for x in positions)
   elif cx in (500,4):assert any(x<16 for x in positions)
   else:assert any(x>480 for x in players) and any(x<32 for x in players),players
   assert all(abs(((b-a+256)&511)-256)<=3 for a,b in zip(players,players[1:])),players
   report['runs'].append({'start':cx,'direction':direction,'cameras':positions,'players':players,'max_cycles':max(cycles)})
   pixels()
  # Pause while the renderer has an active seam, then resume with the same camera.
  write('s240_x',496,2);write('player_px',96,2);write('player_x',12);step();pixels()
  for _ in range(3):step(0)
  for _ in range(3):step(8)
  assert read('monster_paused')==1,'Start did not pause'
  api.frames(3);run('gauntlet_frame_ready')
  for _ in range(3):step(0)
  for _ in range(3):step(8)
  assert read('monster_paused')==0,'Start did not resume'
  pixels();report['pause_resume']=True;report['passed']=True
 finally:
  (d/'report.json').write_text(json.dumps(report,indent=2))
  if api:api.close()
  proc.terminate();proc.wait();log.close()
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()
