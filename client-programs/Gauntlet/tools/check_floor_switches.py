"""AVR pressure-plate chains, visible blinking floors and level-100 seam lanes."""
from level_pack import read_level_pack
import json,shutil,socket,subprocess,time
from check_emulator import Api,ROOT,OUT

def main():
 d=ROOT/'build/floor-switch-check';d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL*.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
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
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n],z),'little')
  def put(n,v,z=1):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v.to_bytes(z,'little'))))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def step(mask=0):
   api.command('STEP_INTO');run('MonstersTick');api.command(f'WRITE_REG R24 {mask&255}');api.command(f'WRITE_REG R25 {mask>>8}');run('gauntlet_frame_ready')
  def load():
   api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
   put('monster_work_limit',0);put('gauntlet_level_request',99);step();run('gauntlet_frame_ready')
   assert read('gauntlet_level')==99
   put('monster_work_limit',0)
  source=(ROOT/'build/levels/099.cpu').read_bytes();pack=read_level_pack((OUT/'LVL099.DAT'))
  chains=[]
  for chain in range(3):
   slot=source[0x66+chain];slots=[]
   while slot<128:slots.append(slot);slot=source[0x580+slot]
   plate=next(s for s in slots if source[0x400+s]==10+chain)
   assert len({pack[15680+s] for s in slots})==1 and pack[15680+plate]
   x,y=source[0x480+plate]//4,source[0x500+plate]//4
   assert all(pack[88384+(y+dy)*64+x+dx]==0 for dy in (0,1) for dx in (0,1))
   load();put('player_keys',0)
   put('player_px',source[0x480+plate]*2,2);put('player_py',source[0x500+plate]*2,2)
   start=sym['__bss_end']&65535;end=min(4352,api.command('READ_REGS')['sp']-64)
   for a in range(start,end,128):api.command(f'WRITE_MEM SRAM {a&4095} '+' '.join(['165']*min(128,end-a)))
   for _ in range(180):
    step()
    if all(api.memory('SPIRAM',15808+s,1)==b'\0' for s in slots):break
   else:raise AssertionError(('chain did not finish',chain))
   assert read('player_keys')==0
   for s in slots:
    x,y=source[0x480+s]//4,source[0x500+s]//4
    for dy in (0,1):assert api.memory('SPIRAM',88384+(y+dy)*64+x,2)==b'\0\0'
   untouched=next((i for i,b in enumerate(api.memory('SRAM',start,end-start)) if b!=165),end-start)
   assert untouched>=64 and not read('s240_missed'),untouched
   chains.append(dict(kind=10+chain,removed_slots=slots,stack_guard=untouched))
  report['pressure_plate_chains']=chains
  # The open seam lane must remain traversable in both directions. The camera
  # currently hands off; this test intentionally does not certify smooth wrap.
  load();put('player_px',492,2);put('player_py',128,2);put('s240_x',272,2);put('s240_y',40,2)
  crossed=False
  for _ in range(18):
   step(128)
   if read('player_px',2)<64:crossed=True
  assert crossed and 0<read('player_px',2)<80
  for _ in range(30):step(64)
  assert read('player_px',2)>450
  report['level100_seam_traversable_both_directions']=True
  lanes=[]
  for y in range(0,465,8):
   cells=[yy*64+xx for yy in range(y//8,y//8+2) for xx in (0,1,2,61,62,63)]
   if any(pack[base+cell] for base in (88384,92224) for cell in cells):continue
   put('player_px',492,2);put('player_py',y,2);put('s240_x',272,2);put('s240_y',min(288,max(0,y-88)),2)
   for _ in range(7):step(128)
   assert read('player_px',2)==1,('right seam lane',y,read('player_px',2))
   for _ in range(7):step(64)
   assert read('player_px',2)==492,('left seam lane',y,read('player_px',2))
   assert not read('s240_missed')
   lanes.append(y)
  assert lanes
  report['reversible_seam_lanes_y']=lanes
  visible=0
  for level in range(101):
   p=read_level_pack((OUT/f'LVL{level:03d}.DAT'));r=(ROOT/f'build/levels/{level:03d}.cpu').read_bytes()
   for slot in range(2,128):
    if r[0x400+slot] not in (1,10,11,12):continue
    x,y=r[0x480+slot]//4,r[0x500+slot]//4
    assert any(p[4128+(y+dy)*64+x+dx] for dy in (0,1) for dx in (0,1))
    visible+=1
  report['visible_floor_objects']=visible
  report['passed']=True
 finally:
  (d/'report.json').write_text(json.dumps(report,indent=2))
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
 print(json.dumps(report,indent=2))

if __name__=='__main__':main()
