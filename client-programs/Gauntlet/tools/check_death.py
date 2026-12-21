"""Death movement, contact drain and exhaustion against original ROM."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/death2120-avr';d.mkdir(exist_ok=True)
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
  import sys
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  rom=list((ROOT/'build/characters/right-game.cpu').read_bytes())
  ram=(ROOT/'build/tas/reference.ram').read_bytes()[865*2048:866*2048]
  for start in ((26,34),(27,35),(0,34),(63,35)):
   for obstacle in ('none','wall','actor','pickup','player','contact20','contact1','contact0','edge','outside'):
    x,y=start;target=((x*8-64)&511,y*8+64)
    hp=20
    if obstacle.startswith('contact'):hp=int(obstacle[7:]);target=(x*8,y*8)
    if obstacle=='edge':target=(x*8+18,y*8+18)
    if obstacle=='outside':target=(x*8+20,y*8)
    target=(target[0]&511,target[1])
    mem=rom.copy();mem[:2048]=ram
    mem[0x100:0x120]=[128]*32;mem[0x300:0x380]=[0]*128
    mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
    mem[0x600:0x680]=[255]*128
    mem[0x75]=mem[0x73]=10;mem[0x40a]=24;mem[0x48a]=x*4;mem[0x50a]=y*4;mem[0x58a]=hp;mem[0x60a]=0
    mem[0x100+x//2]=10;mem[0x480]=target[0]//2;mem[0x500]=target[1]//2
    mem[0xb2]=232;mem[0xb4]=3;mem[0x180:0x187]=[10]+[128]*6;mem[0xac]=0;mem[0xa6]=3;mem[0xa7]=128;mem[0xaa]=0;mem[0xc6]=0;mem[0x6e]=mem[0x6f]=0
    ox=(x-2)&63;oy=y
    if obstacle=='wall':mem[0x300+(oy//2)*4+ox//16]|=1<<((ox//2)&7)
    if obstacle in ('actor','pickup','player'):
     slot=0 if obstacle=='player' else 25
     mem[0x400+slot]=18 if obstacle=='actor' else 16 if obstacle=='pickup' else 1
     mem[0x480+slot]=ox*4;mem[0x500+slot]=oy*4;mem[0x580+slot]=2
     col=0x100+ox//2;mem[0x380+slot]=mem[col];mem[col]=slot
     if slot==0:target=(ox*8,oy*8)
    for name,value,z in (('player_px',target[0],2),('player_py',target[1],2),('player_class',3,1),('player_health',1000,2),('player_x',target[0]//8,1),('player_y',target[1]//8,1),('health_clock',59,1),('player_attack',0,1),('door_group',0,1),('player_firing',0,1)):
     write(name,value,z)
    mem[0x86]=0;mem[0xc4]=32
    mem[0x5f]=(target[0]//2-61)&255;mem[0x61]=min(113,max(0,target[1]//2-61))
    put('SPIRAM',97088,bytes(mem[:2048]))
    put('SPIRAM',off['LEVEL_OCCUPANCY'],bytes(3840))
    put('SPIRAM',96064,bytes(1024))
    put('SPIRAM',96064+10*8,struct.pack('<6BH',x,y,24,0,hp,1,0))
    if obstacle=='actor':put('SPIRAM',96064+25*8,struct.pack('<6BH',ox,oy,18,0,2,1,255))
    cpu=MPU(memory=mem);cpu.pc=0x8fc0;cpu.sp=0xfd;mem[0x1fe:0x200]=[254,127]
    for _ in range(100000):
     if cpu.pc==0x7fff:break
     cpu.step()
    else:raise AssertionError(hex(cpu.pc))
    expected=[mem[0x48a]//4,mem[0x50a]//4]
    api.command('WRITE_REG R24 0');api.command('WRITE_REG R25 0');run('gauntlet_frame_ready')
    actor=list(api.memory('SPIRAM',96064+10*8,8))
    assert actor[:2]==expected,(start,obstacle,actor,expected)
    assert actor[2]==mem[0x40a] and actor[4]==mem[0x58a],(start,obstacle,actor,mem[0x40a],mem[0x58a])
    assert read('player_health',2)==mem[0xb2]+256*mem[0xb4],(start,obstacle,read('player_health',2),mem[0xb2]+256*mem[0xb4])
    if actor[2]:
     assert api.memory('SPIRAM',97088+0x60a,1)[0]==max(0,mem[0x60a]-1)
    cases.append(dict(start=start,obstacle=obstacle,expected=expected,actual=actor[:2],remaining_charges=actor[4],health=read('player_health',2)))
    api.command('STEP_INTO');run('MonstersTick')
  import hashlib
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,
              scope='Death compared with original $8fc0: movement probes, seams, contact range, 6/16-update cooldowns, charges and exhaustion.')
  (ROOT/'build/death2120-avr.json').write_text(json.dumps(report,indent=2)+'\n')
  print('Passed',len(cases),'AVR movement cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
