"""Exit entry must bypass movement and preserve the suspended actor scan."""
import json,socket,subprocess,time,shutil,sys
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def check_replay(trace,ram):
 from check_tas_actor_states import compare
 window=[t for t in trace if 9644<=t['tick']<=9664]
 return len(window)==21 and compare(window,ram,9645)['passed']

def main():
 baseline='--baseline' in sys.argv
 d=ROOT/('build/ghost9646-baseline' if baseline else 'build/ghost9646-native');d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL000.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 firmware=ROOT/'build/ghost9646' if baseline else OUT
 shutil.copy2(firmware/'GAUNT128.UZE',d/'GAUNT128.UZE')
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
  sym={v[2]:int(v[0],16) for line in (firmware/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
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
  import hashlib,itertools
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=list((ROOT/'build/ghost9646/probe-9645-81d6-66.cpu').read_bytes())
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  cases=0
  for hero,kind,fx,fy,buttons in itertools.product(range(4),(16,17),(0,1),(0,1),(16,32,64,128,48,96,192,144)):
   mem=original.copy();mem[0xa6]=hero;mem[0x434]=kind;mem[0x5b4]=28
   mem[0x23]=fx*128;mem[0x21]=fy*128
   # Only the captured exit and player are needed for this ordered-pickup test.
   mem[0x100:0x120]=[128]*32;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128;mem[0x434]=kind
   mem[0x100+(mem[0x4b4]>>3)]=52
   mem[0x75]=66;mem[0x86]=10;mem[0xf]=0
   put('SPIRAM',97088,bytes(mem[:2048]));put('SPIRAM',15808,bytes(mem[0x400:0x480]));put('SPIRAM',15936,bytes(mem[0x580:0x600]));call('NesCache',((24,1),))
   for name,value,size in (
    ('player_px',mem[0x480]*2+fx,2),('player_py',mem[0x500]*2+fy,2),
    ('player_x',mem[0x480]//4,1),('player_y',mem[0x500]//4,1),
    ('player_class',hero,1),('player_health',291,2),('player_count',1,1),
    ('player_attack',0,1),('player_teleport',0,1),('player_transition',0,1),
    ('player_exit',0,1),('player_notice',0,1),('player_dirty',0,1),
    ('player_invulnerable',0,1),('interaction_work',0,1),('gauntlet_level',27,1)):
    write(name,value,size)
   # Original center pickup must bypass $8723, preserving cursor and lists.
   for pc in (0xc248,0xc9b9):mem[pc]=0x60
   cpu=MPU(memory=mem);cpu.x=0;cpu.pc=0x81d6;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(30000):
    if cpu.pc==0x7fff:break
    cpu.step()
   else:raise AssertionError(hex(cpu.pc))
   assert mem[0x75]==66 and mem[0xf]==17
   call('PlayerTick',((24,buttons),(25,0),(22,0)));call('NesCache',((24,0),))
   state=api.memory('SPIRAM',97088,2048)
   assert state[0x75]==mem[0x75] and state[0x86]==mem[0x86],(hero,kind,fx,fy,buttons,'scan resume')
   assert state[0x100:0x120]==bytes(mem[0x100:0x120]) and state[0x380:0x400]==bytes(mem[0x380:0x400]),'exit relinked player'
   assert (read('player_px',2),read('player_py',2))==(mem[0x480]*2+fx,mem[0x500]*2+fy)
   assert read('player_exit')==1 and read('player_transition')==60
   cases+=1
  report=dict(passed=True,cases=cases,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),scope='NES exit pickup versus native PlayerTick for four heroes, both exit kinds, four fractional alignments and eight movement directions; preserved actor-scan cursor, column links and exit snap.')
  (ROOT/'build/ghost9646-native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
