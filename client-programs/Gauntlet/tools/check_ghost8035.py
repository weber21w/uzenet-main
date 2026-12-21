"""Ghost equipment damage versus NES $8359."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/ghost8035-native';d.mkdir(exist_ok=True)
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
  import sys,hashlib,itertools
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=list((ROOT/'build/move7512/probe-7511-8b47-0.cpu').read_bytes());cases=[]
  slot=64
  for hero,prior,hp in itertools.product(range(4),range(64),range(1,4)):
   mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
   mem[0x440]=18;mem[0x4c0]=mem[0x540]=80;mem[0x5c0]=hp;mem[0x10a]=slot;mem[0xac]=prior;mem[0xa6]=hero;mem[0xaa]=0;mem[0x65]=100;mem[0x76]=0;mem[0xb2]=244;mem[0xb4]=1;mem[0x6e]=0
   put('SPIRAM',97088,bytes(mem[:2048]));call('NesCache',((24,1),))
   put('SPIRAM',off['LEVEL_ACTORS']+slot*8,struct.pack('<6BH',20,20,18,0,hp,1,0))
   put('SPIRAM',off['LEVEL_OBJECT_KIND']+slot,bytes([18]))
   for name,value,size in [('player_upgrades',prior,1),('player_class',hero,1),('player_health',500,2),('player_firing',0,1),('player_invulnerable',0,1),('monster_active',1,1)]:write(name,value,size)
   cpu=MPU(memory=mem);cpu.pc=0x8359;cpu.x=0;cpu.y=slot;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(100000):
    if cpu.pc==0x7fff:break
    cpu.step()
   else:raise AssertionError(hex(cpu.pc))
   call('CollectGhost',((24,slot+1),));call('NesCache',((24,0),))
   state=api.memory('SPIRAM',97088,2048)
   actual=read('player_health',2);expected=mem[0xb2]+256*mem[0xb4]
   assert actual==expected,(hero,prior,hp,actual,expected)
   assert api.memory('SPIRAM',off['LEVEL_ACTORS']+slot*8+2,1)==bytes(1)
   assert state[0x65]==mem[0x65] and state[0x100:0x120]==bytes(mem[0x100:0x120]) and state[0x380:0x400]==bytes(mem[0x380:0x400]),(hero,prior,hp,'free/list state')
   cases.append(dict(hero=hero,equipment=prior,strength=hp,health=actual))
  report=dict(passed=True,cases=cases,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),scope='ROM $8359 versus native CollectGhost: all four heroes, 64 equipment masks and three ghost strengths; health, ghost removal and free/column lists.')
  (ROOT/'build/ghost8035-native.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'ROM/native ghost contact cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
