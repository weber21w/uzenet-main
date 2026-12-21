"""Stun activation and expiry versus NES pickup and mode dispatch."""
import json,socket,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def check_replay(continuation):
 samples={c['update']:c for c in continuation}
 return all(i in samples and not samples[i]['differences'] for i in (12985,13104,13105,13106)) and samples[12985]['actual']['y']==296

def main():
 d=ROOT/'build/move12985-native';d.mkdir(exist_ok=True)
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
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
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
  import hashlib,itertools,sys
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=list((ROOT/'build/move12985/probe-12984-81d6-12.cpu').read_bytes())
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  cases=0;slot=93
  for hero,equipment,buttons in itertools.product(range(4),(0,4),(0,16,32,64,128,48,96,192,144,256,272,1)):
   mem=original.copy();mem[:2048]=(ROOT/'build/tas/reference.ram').read_bytes()[12984*2048:12985*2048]
   mem[0xa6]=hero;mem[0xac]=equipment;mem[0xf]=0;mem[0x600]=0
   mem[0x100:0x120]=[128]*32;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
   mem[0x100+31]=slot;mem[0x400+slot]=1;mem[0x480]=248;mem[0x500]=148
   put('SPIRAM',97088,bytes(mem[:2048]));put('SPIRAM',15808,bytes(mem[0x400:0x480]));call('NesCache',((24,1),))
   for base in (88384,11840,92224):put('SPIRAM',base,bytes(3840))
   for name,value,size in (('player_px',496,2),('player_py',296,2),('player_x',62,1),('player_y',37,1),('player_class',hero,1),('player_upgrades',equipment,1),('player_health',505,2),('player_count',1,1),('player_attack',0,1),('player_teleport',0,1),('player_transition',0,1),('player_exit',0,1),('player_notice',0,1),('player_dirty',0,1),('player_invulnerable',0,1),('interaction_work',0,1),('player_bombs',9,1)):
    write(name,value,size)
   def nes(pc):
    cpu=MPU(memory=mem);cpu.x=0;cpu.pc=pc;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
    for _ in range(50000):
     if cpu.pc==0x7fff:return
     cpu.step()
    raise AssertionError(hex(cpu.pc))
   nes(0x81d6)
   assert mem[0xf]==1 and mem[0x600]==120 and mem[0x400+slot]==0
   call('PlayerTick',((24,buttons&255),(25,buttons>>8),(22,0)));call('NesCache',((24,0),))
   assert (read('player_px',2),read('player_py',2))==(496,296),(hero,equipment,buttons,'stun must precede movement')
   assert read('player_attack')==249 and read('player_bombs')==9
   state=api.memory('SPIRAM',97088,2048)
   for begin,end in ((0x65,0x66),(0x100,0x120),(0x380,0x400),(0x400,0x480)):
    assert state[begin:end]==bytes(mem[begin:end]),(hero,equipment,buttons,hex(begin))
   cases+=1
  # $867d clears stun only on its own final dispatch, without moving.
  # Saturating $9824 timer pass runs after each player's dispatch.
  write('player_class',3);write('player_upgrades',4)
  mem[0x600]-=1
  for step in range(1,122):
   blocked=bool(mem[0xf])
   if blocked:nes(0x867d)
   if mem[0x600]:mem[0x600]-=1
   write('interaction_work',0)
   call('PlayerTick',((24,16),(25,0),(22,0)))
   assert read('player_py',2)==(296 if blocked else 292),(step,'stun expiry',mem[0xf],mem[0x600],read('player_py',2))
  report=dict(passed=True,activation_cases=cases,countdown_dispatches=121,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
  (ROOT/'build/move12985-native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
