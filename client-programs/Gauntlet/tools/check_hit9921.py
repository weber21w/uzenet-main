"""Grunt and demon melee armour damage versus the original ROM."""
import json,socket,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def check_replay(continuation):
 sample=next((c for c in continuation if c['update']==9921),None)
 return sample is not None and not sample['differences'] and sample['actual']['health']==808

def main():
 d=ROOT/'build/hit9921-native';d.mkdir(exist_ok=True)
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
  import hashlib,itertools,struct,sys
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=list((ROOT/'build/hit9921/probe-9920-8fc0-73.cpu').read_bytes())
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  cases=0;slot=64
  scenarios=[(hero,equipment,hp,kind,500,0) for hero,equipment,hp,kind in itertools.product(range(4),range(64),range(1,4),(19,20))]
  scenarios += [(hero,equipment,hp,kind,health,immune) for hero,equipment,hp,kind,health,immune in itertools.product(range(4),(0,32),(1,3),(19,20),(1,4),(0,1))]
  for hero,equipment,hp,kind,health,immune in scenarios:
   mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x300:0x380]=[0]*128;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
   mem[0x10c]=slot;mem[0x440]=kind;mem[0x4c0]=mem[0x540]=100;mem[0x5c0]=hp;mem[0x480]=mem[0x500]=100
   mem[0x74]=slot;mem[0x76]=0;mem[0xa6]=hero;mem[0xac]=equipment;mem[0xaa]=32 if immune else 0;mem[0xb2]=health&255;mem[0xb4]=health>>8;mem[0x6e]=mem[0x6f]=0
   put('SPIRAM',97088,bytes(mem[:2048]));call('NesCache',((24,1),))
   put('SPIRAM',96064+slot*8,struct.pack('<6BH',25,25,kind,0,hp,1,0))
   for name,value,size in (
    ('player_px',200,2),('player_py',200,2),('player_class',hero,1),('player_health',health,2),('player_count',1,1),
    ('player_enabled',1,1),('player_invulnerable',immune,1),('player_upgrades',equipment,1),('player_repellent',0,1)):
    write(name,value,size)
   # Execute the common grunt/demon contact path; exclude presentation only.
   for pc in (0xc248,0x8f7f,0xa820):mem[pc]=0x60
   cpu=MPU(memory=mem);cpu.y=slot;cpu.pc=0x9120;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(30000):
    if cpu.pc==0x7fff:break
    cpu.step()
   else:raise AssertionError(hex(cpu.pc))
   call('NativeActor',((24,0),(22,slot)))
   expected=mem[0xb2]+256*mem[0xb4];actual=read('player_health',2)
   assert actual==expected,(hero,equipment,hp,kind,health,immune,actual,expected)
   cases+=1
  report=dict(passed=True,cases=cases,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),scope='ROM $9120 versus native melee dispatch: four heroes, all64 equipment masks, three strengths, grunts/demons; low-health saturation and immunity controls.')
  (ROOT/'build/hit9921-native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
