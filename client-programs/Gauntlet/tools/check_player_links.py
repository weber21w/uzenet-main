"""Player spatial-list relinking after movement."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/player-links1471-avr';d.mkdir(exist_ok=True)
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
  write('monster_work_limit',0)
  for x,mask,dx,dy in ((267,128,3,0),(271,128,3,0),(272,64,-3,0),(267,32,0,3),(267,0,0,0),(267,384,0,0)):
    y=160
    for name,value,z in (('player_px',x,2),('player_py',y,2),('player_health',1000,2),('player_x',x//8,1),('player_y',y//8,1),('health_clock',59,1),('player_attack',0,1),('door_group',0,1),('player_class',3,1)):
     write(name,value,z)
    put('SPIRAM',97088+0x100,bytes([128])*32);put('SPIRAM',97088+0x380,bytes([128])*128)
    put('SPIRAM',97088+0x400,bytes(128));put('SPIRAM',97088+0x300,bytes(128))
    # Player starts behind an unrelated object in its column; movement must
    # reinsert at the head even if it stays within the same column.
    for address,value in ((0x100+x//16,25),(0x399,0),(0x380,128),(0x400,1),(0x419,16),(0x480,x//2),(0x499,(x//16)*8),(0x500,y//2),(0x519,16),(0x86,0),(0x6e,0),(0x6f,0)):
     put('SPIRAM',97088+address,bytes([value]))
    api.command(f'WRITE_REG R24 {mask&255}');api.command(f'WRITE_REG R25 {mask>>8}');run('gauntlet_frame_ready')
    actual=(read('player_px',2),read('player_py',2));assert actual==(x+dx,y+dy),(x,mask,actual)
    heads=list(api.memory('SPIRAM',97088+0x100,32));links=list(api.memory('SPIRAM',97088+0x380,128))
    expected=[128]*32;expected[x//16]=25
    if dx or dy:
     expected[(x+dx)//16]=0
     assert links[0]==(25 if (x+dx)//16==x//16 else 128) and links[25]==128,(heads,links[:26])
    else:assert links[25]==0 and links[0]==128
    assert heads==expected,(x,mask,heads,expected)
    assert api.memory('SPIRAM',97088+0x480,1)[0]==(x+dx)//2
    assert api.memory('SPIRAM',97088+0x500,1)[0]==(y+dy)//2
    cases.append(dict(x=x,input=mask,actual=actual))
    api.command('STEP_INTO');run('MonstersTick')
  import hashlib
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,
              scope='Compiled AVR player object-list maintenance: same-column reorder, both column-crossing directions, vertical movement, idle and fire controls.')
  (ROOT/'build/player-links1471-avr.json').write_text(json.dumps(report,indent=2)+'\n')
  print('Passed',len(cases),'AVR player-list cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
