"""Enemy shot viewport clipping versus original ROM $b0d6."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/shot8439-native';d.mkdir(exist_ok=True)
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
  for name in ('LEVEL_BLOCKED','LEVEL_OCCUPANCY'):put('SPIRAM',off[name],bytes(3840))
  put('SPIRAM',11840,bytes(3840))
  scenarios=[]
  for cx,cy in itertools.product((0,83,200),(0,100,113)):
   for delta in (-2,0,1,2,3,110,111,112,113,126,127,128,129):
    scenarios += [(cx,cy,delta,40),(cx,cy,40,delta)]
  scenarios += [(83,100,17,112),(83,100,21,108)]
  for cx,cy,dx,dy in scenarios:
   x=(cx+dx)&255;y=(cy+dy)&255
   mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x300:0x380]=[0]*128;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
   mem[0x430]=20;mem[0x39:0x43]=[128]*10;mem[0x40]=91;mem[0x36]=48;mem[0x4a]=x;mem[0x54]=y;mem[0x5f]=cx;mem[0x61]=cy;mem[0x0c]=0
   put('SPIRAM',97088,bytes(mem[:2048]));call('NesCache',((24,1),));put('SRAM',cache+512+56,bytes([cx]))
   write('player_count',1);write('player_health',0,2)
   put('SPIRAM',120160,struct.pack('<HHBB',x*2,y*2,2,49)+bytes(30))
   cpu=MPU(memory=mem);cpu.pc=0xb0d6;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(100000):
    if cpu.pc==0x7fff:break
    cpu.step()
   else:raise AssertionError(hex(cpu.pc))
   call('FireballsTick',((24,0),))
   actual=api.memory('SPIRAM',120165,1)[0]!=0;expected=mem[0x40]!=128
   assert actual==expected,(cx,cy,dx,dy,actual,expected)
   cases.append(dict(origin=[cx,cy],offset=[dx,dy],alive=actual))
  report=dict(passed=True,cases=cases,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),scope='Original ROM $b0d6 versus native single-player FireballsTick: viewport edge bounds, horizontal wrap, and clipping before grid-intersection bypass. Co-op retains existing world-wide shots.')
  (ROOT/'build/shot8439-native.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'ROM/native projectile viewport cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()

