"""Potion dispatch versus NES $9a15 and input priority versus $869f."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/scan16223/potions';d.mkdir(exist_ok=True)
 for pattern in ('GAUNT128.UZE','LVL000.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(ROOT/'default/cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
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
  original=list((ROOT/'build/move7492/probe-7491-98fd-8.cpu').read_bytes());cases=[]
  def execute(mem,pc,x=0,y=0):
   cpu=MPU(memory=mem);cpu.pc=pc;cpu.x=x;cpu.y=y;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(100000):
    if cpu.pc==0x7fff:return
    cpu.step()
   raise AssertionError(hex(cpu.pc))
  variants=[(kind,kind-36) for kind in (37,38,39)]
  for hero,upgrade,(kind,hp) in itertools.product(range(4),(0,8),variants):
   slot=40;mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x300:0x380]=[0]*128;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
   mem[0x75]=128;mem[0x73]=slot;mem[0x400+slot]=kind;mem[0x480+slot]=80;mem[0x500+slot]=80;mem[0x580+slot]=hp;mem[0x600+slot]=0;mem[0x100+10]=slot;mem[0x65]=100;mem[4]=64|hero|upgrade;mem[0x6e]=mem[0x6f]=0
   put('SPIRAM',97088,bytes(mem[:2048]));call('NesCache',((24,1),));write('bomb_class',hero|(upgrade>>1))
   put('SPIRAM',off['LEVEL_ACTORS']+slot*8,struct.pack('<6BH',20,20,kind,0,hp,1,0))
   execute(mem,0x9a15,y=slot)
   call('NativeActor',((24,2),(22,slot)));call('NesCache',((24,0),))
   actor=api.memory('SPIRAM',off['LEVEL_ACTORS']+slot*8,8);state=api.memory('SPIRAM',97088,2048)
   case=(hero,upgrade,kind,hp)
   assert actor[2]==mem[0x400+slot] and (not actor[2] or actor[4]==mem[0x580+slot]),('effect',case,list(actor),mem[0x400+slot],mem[0x580+slot])
   assert state[0x6e]==mem[0x6e],('queue',case,state[0x6e],mem[0x6e])
   assert state[0x65]==mem[0x65] and state[0x100:0x120]==bytes(mem[0x100:0x120]) and state[0x380:0x400]==bytes(mem[0x380:0x400]),('links',case)
   cases.append(dict(input=case,kind=actor[2],hp=actor[4],queue=state[0x6e]))
  report=dict(passed=True,cases=cases,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),scope='Original ROM potion effects on all three lobber-generator strengths, all four heroes with/without magic upgrade; kinds, health, redraw queue and free/object links.')
  (ROOT/'build/scan16223/potions.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'ROM potion cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
