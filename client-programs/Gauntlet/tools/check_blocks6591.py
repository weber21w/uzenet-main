"""Push-block movement versus original NES $8fc0/$94f6."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/blocks6591-native';d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL000.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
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
  off['LEVEL_MAP']=4128
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def step(mask=0):
   api.command(f'SET_INPUT 0 {mask} 20');api.command('STEP_INTO');run('gauntlet_update_begin');run('gauntlet_frame_ready')
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('FireballsTick')
  sp=api.command('READ_REGS')['sp'];cache=sym['s240_cache']&4095
  def redirect(name,args=()):
   put('SRAM',sp+1,(sym[name]//2).to_bytes(2,'big'))
   for reg,value in args:api.command(f'WRITE_REG R{reg} {value}')
   api.command('STEP_INTO');run(name)
   api.command('WRITE_MEM IO 93 '+str(sp&255)+' '+str(sp>>8))
  redirect('PlayerOtherClass',((24,1),))
  def call(name,args=()):
   redirect(name);redirect('PlayerOtherClass',args)
  import sys,hashlib
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=list((ROOT/'build/move6591/probe-6573-8fc0-3.cpu').read_bytes());cases=[]
  dx=(0,1,1,1,0,-1,-1,-1);dy=(1,1,0,-1,-1,-1,0,1)
  slot=10
  put('SPIRAM',off['LEVEL_ACTORS'],bytes(1024))
  for name in ('LEVEL_BASE_MAP','LEVEL_BASE_ATTR','LEVEL_BLOCKED'):put('SPIRAM',off[name],bytes(3840))
  write('player_count',1);write('player_enabled',1)
  art=list(api.memory('SPIRAM',off['LEVEL_OBJECT_ART']+15,5))
  for start in ((20,20),(21,21),(0,20),(63,21)):
   for direction in range(9):
    for obstacle in ('none','terrain','object'):
     x,y=start;ox=(x+2*dx[direction&7])&63;oy=y+2*dy[direction&7]
     mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x300:0x380]=[0]*128;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
     mem[0x75]=mem[0x73]=slot;mem[0x400+slot]=3;mem[0x480+slot]=x*4;mem[0x500+slot]=y*4;mem[0x580+slot]=direction;mem[0x600+slot]=0;mem[0x100+x//2]=slot;mem[0x6e]=7
     if obstacle=='terrain':mem[0x300+(oy//2)*4+ox//16]|=1<<((ox//2)&7)
     if obstacle=='object':
      mem[0x419]=16;mem[0x499]=ox*4;mem[0x519]=oy*4;mem[0x399]=mem[0x100+ox//2];mem[0x100+ox//2]=25
     put('SPIRAM',97088,bytes(mem[:2048]));call('NesCache',((24,1),))
     put('SPIRAM',off['LEVEL_ACTORS']+slot*8,struct.pack('<6BH',x,y,3,0,direction,1,0))
     put('SPIRAM',off['LEVEL_OBJECT_KIND']+slot,bytes([3]))
     for name in ('LEVEL_MAP','LEVEL_OCCUPANCY'):put('SPIRAM',off[name],bytes(3840))
     call('Occupy',((24,x),(22,y),(20,slot+1)))
     call('LevelMonster',((24,x),(22,y),(20,3),(18,0)))
     cpu=MPU(memory=mem);cpu.pc=0x8fc0;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
     for _ in range(100000):
      if cpu.pc==0x7fff:break
      cpu.step()
     else:raise AssertionError(hex(cpu.pc))
     call('NativeActor',((24,0),(22,slot)))
     actual=list(api.memory('SPIRAM',off['LEVEL_ACTORS']+slot*8,8));expected=[mem[0x480+slot]//4,mem[0x500+slot]//4,mem[0x580+slot],mem[0x600+slot]]
     assert [actual[0],actual[1],actual[4],actual[6]]==expected,(start,direction,obstacle,actual,expected)
     call('NesCache',((24,0),));state=api.memory('SPIRAM',97088,2048)
     assert state[0x6e]==mem[0x6e],('queue',start,direction,obstacle,state[0x6e],mem[0x6e])
     assert state[0x100:0x120]==bytes(mem[0x100:0x120]) and state[0x380:0x400]==bytes(mem[0x380:0x400]),('links',start,direction,obstacle)
     nx,ny=actual[:2];newcells={((nx+c)&63,ny+r) for r in range(2) for c in range(2)}
     for r in range(2):
      for c in range(2):
       xx=(nx+c)&63;yy=ny+r;cell=yy*64+xx
       assert api.memory('SPIRAM',off['LEVEL_MAP']+cell,1)[0]==art[r*2+c],('art',start,direction,obstacle)
       assert api.memory('SPIRAM',off['LEVEL_OCCUPANCY']+cell,1)[0]==slot+1
       old=((x+c)&63,y+r)
       if old not in newcells:
        cell=old[1]*64+old[0]
        assert api.memory('SPIRAM',off['LEVEL_MAP']+cell,1)==b'\0'
        assert api.memory('SPIRAM',off['LEVEL_OCCUPANCY']+cell,1)==b'\0'
     cases.append(dict(start=start,direction=direction,obstacle=obstacle,after=expected,queue=state[0x6e]))
  # Contact arms a push, and neither weapon damage nor potion transforms it.
  push_cases=[]
  for hero in range(4):
   for direction in range(8):
    write('player_class',hero);write('player_direction',direction);write('player_attack',0);write('player_firing',0);write('interaction_work',0)
    put('SPIRAM',off['LEVEL_ACTORS']+slot*8,struct.pack('<6BH',20,20,3,0,8,1,255))
    call('BumpMonster',((24,slot+1),))
    actual=list(api.memory('SPIRAM',off['LEVEL_ACTORS']+slot*8,8))
    assert actual[4]==direction and actual[6]==0 and read('player_attack')==18 and read('interaction_work')==1
    push_cases.append(dict(hero=hero,direction=direction))
  report=dict(passed=True,cases=cases,push_cases=push_cases,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),scope='Native versus original dispatch:9 stored directions, even/odd anchors and both horizontal seams, clear/terrain/object obstruction, cooldown/state, column links and draw queue; native tile/occupancy cleanup and four-hero push arming.')
  (ROOT/'build/blocks6591-native.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'ROM movement cases and',len(push_cases),'push cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
