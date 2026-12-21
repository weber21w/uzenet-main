"""Hidden wall allocation and deferred redraws versus NES routines."""
import json,socket,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'
def check_replay(continuation):
 window=[c for c in continuation if 12781<=c['update']<=12785]
 return len(window)==5 and all(not c['differences'] for c in window) and window[-1]['actual']['y']==216

def main():
 d=ROOT/'build/scan12785-native';d.mkdir(exist_ok=True)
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
  original=list((ROOT/'build/scan12785/probe-12781-98fd-0.cpu').read_bytes())
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  pack=(OUT/'LVL036.DAT').read_bytes()
  for base,size in ((11840,3840),(88384,3840),(15808,256)):
   put('SPIRAM',base,pack[base:base+size])
  kinds={0}
  for p in (ROOT/'build/levels').glob('*.cpu'):
   m=p.read_bytes();kinds.update(m[0x580+i] for i in range(128) if m[0x400+i]==4)
  cases=0;slot=45
  for kind,mode in itertools.product(sorted(kinds),range(4)):
   mem=original.copy();mem[:2048]=(ROOT/'build/tas/reference.ram').read_bytes()[12781*2048:12782*2048]
   mem[0x5ad]=kind;mem[0x6e]=mem[0x6f]=0;mem[0x6a]=128
   child=mem[0x65]
   if mode==1:mem[0x380+child]=128 # hidden contents can consume final slot
   if mode==2:mem[0x65]=128
   if mode==3:mem[0x6a]=0
   put('SPIRAM',97088,bytes(mem[:2048]));put('SPIRAM',15808,bytes(mem[0x400:0x480]));put('SPIRAM',15936,bytes(mem[0x580:0x600]));call('NesCache',((24,1),))
   write('exit_next',1 if mode==3 else 0);write('interaction_work',0)
   def nes(pc,x=0,y=slot):
    cpu=MPU(memory=mem);cpu.x=x;cpu.y=y;cpu.pc=pc;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
    for _ in range(100000):
     if cpu.pc==0x7fff:return
     cpu.step()
    raise AssertionError(('NES did not return',hex(cpu.pc),kind))
   mem[0x88]=mem[0x480+slot];mem[0x89]=mem[0x500+slot]
   nes(0x8003,4)
   call('Reveal',((24,slot+1),(22,1)));call('NesCache',((24,0),))
   state=api.memory('SPIRAM',97088,2048)
   for begin,end in ((0x65,0x66),(0x100,0x120),(0x380,0x400),(0x400,0x480),(0x580,0x600)):
    assert state[begin:end]==bytes(mem[begin:end]),(kind,'reveal',hex(begin),[(i,state[i],mem[i]) for i in range(begin,end) if state[i]!=mem[i]])
   assert state[0x6e]==mem[0x6e],(kind,'reveal queue',state[0x6e],mem[0x6e])
   assert read('exit_next')==(1 if mode==3 else 0 if mode==2 else slot+1)
   if mode>=2:
    cases+=1;continue
   nes(0xad56)
   call('Reveal',((24,slot+1),(22,255)));call('NesCache',((24,0),))
   state=api.memory('SPIRAM',97088,2048)
   for begin,end in ((0x65,0x66),(0x100,0x120),(0x380,0x400),(0x400,0x480)):
    assert state[begin:end]==bytes(mem[begin:end]),(kind,'remove',hex(begin))
   assert state[0x6e]==mem[0x6e],(kind,'remove queue',state[0x6e],mem[0x6e])
   cases+=1
  report=dict(passed=True,cases=cases,contents=sorted(kinds),binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
  (ROOT/'build/scan12785-native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()

