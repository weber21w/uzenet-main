"""AVR actor seam crossing, occupancy, and tile/mirror regression."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/seam1037-avr';d.mkdir(exist_ok=True)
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
  off=json.loads((OUT/'level1.json').read_text())['regions']
  off['LEVEL_INTERACTION']=11840
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def step(mask=0):
   api.command(f'SET_INPUT 0 {mask} 20');api.command('STEP_INTO');run('gauntlet_update_begin');run('gauntlet_frame_ready')
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('MonstersTick')
  write('player_count',1);write('monster_work_limit',0)
  for name in ('LEVEL_BLOCKED','LEVEL_OCCUPANCY'):
   put('SPIRAM',off[name],bytes(3840))
  put('SPIRAM',11840,bytes(3840));put('SPIRAM',97088+0x100,bytes([128])*32)
  cases=[]
  write('monster_work_limit',1)
  for start,target in ((0,476),(63,32)):
   for blocked in (False,True):
    write('player_px',target,2);write('player_py',270,2);write('player_x',target//8);write('player_y',33)
    write('player_health',1000,2);write('health_clock',59);write('player_attack',0);write('door_group',0)
    for name in ('LEVEL_BLOCKED','LEVEL_OCCUPANCY'):put('SPIRAM',off[name],bytes(3840))
    put('SPIRAM',97088+0x100,bytes([128])*32);put('SPIRAM',97088+0x380,bytes([128])*128)
    put('SPIRAM',97088+0x400,bytes(128));put('SPIRAM',97088+0x600,bytes(128))
    for address,value in ((97088+0xc4,32),(97088+0xc6,0),(97088+0x86,0),(97088+0x6e,0),(97088+0x6f,0),(97088+0x100+start//2,97),(97088+0x461,18),(97088+0x561,112),(15808+97,18)):
     put('SPIRAM',address,bytes([value]))
    put('SPIRAM',96064+97*8,struct.pack('<6BH',start,28,18,0,3,1,0))
    for yy in (28,29):
     for xx in (start,(start+1)&63):put('SPIRAM',off['LEVEL_OCCUPANCY']+yy*64+xx,bytes([98]))
    if blocked:put('SPIRAM',off['LEVEL_BLOCKED']+28*64+(63 if start==0 else 1),bytes([1]))
    maps=[bytearray(api.memory('SPIRAM',base,3840)) for base in (4128,7968)]
    bases=[api.memory('SPIRAM',off[name],3840) for name in ('LEVEL_BASE_MAP','LEVEL_BASE_ATTR')]
    guard=sym['__bss_end']&65535;put('SRAM',guard,bytes([165])*64)
    api.command('WRITE_REG R24 0');api.command('WRITE_REG R25 0');run('gauntlet_frame_ready')
    assert api.memory('SRAM',guard,64)==bytes([165])*64,'seam drawing stack guard'
    actor=api.memory('SPIRAM',96064+97*8,8)
    x=start if blocked else (63 if start==0 else 0);y=29;direction=0 if blocked else (7 if start==0 else 1)
    assert list(actor[:4])==[x,y,18,direction],(start,blocked,list(actor))
    expected=bytearray(3840)
    for yy in (y,y+1):
     for xx in (x,(x+1)&63):expected[yy*64+xx]=98
    assert api.memory('SPIRAM',off['LEVEL_OCCUPANCY'],3840)==expected,'occupancy must wrap within each row'
    art=api.memory('SPIRAM',off['LEVEL_ENEMY_ART']+direction*5,5)
    for i in range(4):
     cell=(y+i//2)*64+((x+i%2)&63)
     assert api.memory('SPIRAM',4128+cell,1)[0]==art[i],('tile',start,blocked,i)
     assert api.memory('SPIRAM',7968+cell,1)[0]==art[4],('palette',start,blocked,i)
    exposed=(3,7,5,13,12,14,10,11)[direction]
    for i in range(4):
     old_cell=(28+i//2)*64+((start+i%2)&63)
     if exposed&(1<<i):
      for expected,base in zip(maps,bases):expected[old_cell]=base[old_cell]
    for i in range(4):
     cell=(y+i//2)*64+((x+i%2)&63)
     maps[0][cell]=art[i];maps[1][cell]=art[4]
    for address,expected in zip((4128,7968),maps):
     assert api.memory('SPIRAM',address,3840)==expected,('whole tile map changed outside footprint',address,start,blocked)
    for row in range(y*8,(y+2)*8):
     line=api.memory('SPIRAM',16384+row*134,134)
     assert line[:6]==line[128:],('panorama seam mirror',start,blocked,row)
    cases.append(dict(start=start,blocked=blocked,x=x,y=y,direction=direction))
    api.command('STEP_INTO');run('MonstersTick')
  import hashlib
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,
              scope='AVR left/right seam movement and blocked-edge controls; complete occupancy/tile/palette maps, panorama mirror and64-byte stack guard checked.')
  (ROOT/'build/seam1037-avr.json').write_text(json.dumps(report,indent=2)+'\n')
  print('Passed',len(cases),'AVR seam cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
