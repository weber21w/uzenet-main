"""Kind-26 projectile armour damage versus original ROM $b0d6."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/past14000/projectile-damage';d.mkdir(exist_ok=True)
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
  original=list(next((ROOT/'build/past14000').glob('probe-14276-98fd-*.cpu')).read_bytes());cases=[]
  for name in ('LEVEL_BLOCKED','LEVEL_OCCUPANCY'):put('SPIRAM',off[name],bytes(3840))
  put('SPIRAM',11840,bytes(3840))
  scenarios=[(hero,equipment,500,0) for hero,equipment in itertools.product(range(4),range(64))]
  scenarios += [(hero,equipment,health,invulnerable) for hero,equipment,health,invulnerable in itertools.product(range(4),(0,32),(1,3,4),(0,1))]
  for hero,equipment,health,invulnerable in scenarios:
   mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x300:0x380]=[0]*128;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
   mem[0x10c]=0;mem[0x400]=0x49;mem[0x430]=26;mem[0x480]=99;mem[0x500]=199
   mem[0xac]=equipment;mem[0xa6]=hero;mem[0xaa]=32 if invulnerable else 0;mem[0xb2]=health&255;mem[0xb4]=health>>8
   mem[0x39:0x43]=[128]*10;mem[0x40]=72;mem[0x36]=48;mem[0x4a]=101;mem[0x54]=201;mem[0x5f]=80;mem[0x61]=150;mem[0x0c]=0
   put('SPIRAM',97088,bytes(mem[:2048]));call('NesCache',((24,1),));put('SRAM',cache+512+56,bytes([80]))
   for name,value,size in [('player_count',1,1),('player_upgrades',equipment,1),('player_class',hero,1),('player_health',health,2),('player_px',198,2),('player_py',398,2),('player_invulnerable',invulnerable,1)]:write(name,value,size)
   put('SPIRAM',120160,struct.pack('<HHBB',202,402,2,49)+bytes(30))
   cpu=MPU(memory=mem);cpu.pc=0xb0d6;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(100000):
    if cpu.pc==0x7fff:break
    cpu.step()
   else:raise AssertionError(hex(cpu.pc))
   call('FireballsTick',((24,0),))
   actual=read('player_health',2);expected=mem[0xb2]+256*mem[0xb4]
   assert actual==expected,(hero,equipment,health,invulnerable,actual,expected)
   assert mem[0x40]==128 and api.memory('SPIRAM',120165,1)==bytes(1),('shot consumed',hero,equipment)
   cases.append(dict(hero=hero,equipment=equipment,health=health,invulnerable=invulnerable,remaining=actual))
  report=dict(passed=True,cases=cases,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),scope='Original ROM $b0d6 projectile collision versus native FireballsTick: four heroes and all64 equipment masks; low-health saturation and invulnerability controls; projectile consumption.')
  (ROOT/'build/past14000/projectile-damage.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'ROM/native projectile armour cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()

