"""Wall adjacency flags versus the original 6502 routine."""
import hashlib,itertools,json,shutil,socket,subprocess,sys,time
import check_emulator
from check_emulator import Api,ROOT
FIRMWARE=ROOT/(sys.argv[1] if len(sys.argv)>1 else 'default')
check_emulator.OUT=FIRMWARE

def main():
 d=ROOT/'build/actor19468/wall-test';d.mkdir(parents=True,exist_ok=True)
 for pattern in ('GAUNT128.UZE','LVL000.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in FIRMWARE.glob(pattern):shutil.copy2(p,d/p.name)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(ROOT/'default/cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None
 try:
  end=time.monotonic()+20
  while api is None:
   try:api=Api(port)
   except OSError:
    if time.monotonic()>end:raise
    time.sleep(.1)
  sym={v[2]:int(v[0],16) for line in (FIRMWARE/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def write(n,v):put('SRAM',sym[n]&4095,bytes([v]))
  def read(n):return api.memory('SRAM',sym[n]&4095,1)[0]
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('FireballsTick')
  sp=api.command('READ_REGS')['sp']
  def redirect(name,args=()):
   put('SRAM',sp+1,(sym[name]//2).to_bytes(2,'big'))
   for reg,value in args:api.command(f'WRITE_REG R{reg} {value}')
   api.command('STEP_INTO');run(name)
   api.command(f'WRITE_MEM IO 93 {sp&255} {sp>>8}')
  redirect('PlayerOtherClass',((24,1),))
  def call(name,args=()):redirect(name);redirect('PlayerOtherClass',args)
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  rom=list((ROOT/'build/actor19468/reference/probe-19467-98fd.cpu').read_bytes())
  def original(mem,pc,y=0):
   cpu=MPU(memory=mem,pc=pc);cpu.y=y;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(100000):
    if cpu.pc==0x7fff:return
    cpu.step()
   raise AssertionError(hex(cpu.pc))
  cases=[]
  # Compare native neighbor presence with the ROM's eight-bit adjacency mask.
  for flags,terrain,objects in itertools.product((0,128),(0,255),(0,7)):
   m=rom.copy();m[:2048]=bytes(2048)
   m[0x100:0x120]=[128]*32;m[0x380:0x400]=[128]*128
   m[0xc6]=flags;m[0x70]=20;m[0x71]=20
   m[0x300:0x380]=[terrain]*128
   interaction=bytearray(4096);kinds=bytearray(128)
   coords=[]
   for i in range(8):
    x=(20+m[0xb3eb+i])&62;y=(20+m[0xb3e3+i])&62;coords.append((x,y))
    if objects and i%2==0:
     slot=10+i;m[0x380+slot]=m[0x100+(x>>1)];m[0x100+(x>>1)]=slot
     m[0x400+slot]=objects;m[0x480+slot]=x*4;m[0x500+slot]=y*4
     interaction[y*64+x]=slot+1;kinds[slot]=objects
   put('SPIRAM',97088,bytes(m[:2048]));put('SPIRAM',15808,kinds)
   # Obtain the interaction-map address from the generated header.
   import re
   header=(ROOT/'default/level.h').read_text()
   address=int(re.search(r'#define LEVEL_INTERACTION (\d+)',header)[1])
   put('SPIRAM',address,interaction);put('SPIRAM',15808,kinds)
   original(m,0xadac);expected=m[0x93]
   actual=0
   for i,(x,y) in enumerate(coords):
    call('WallPresent',((24,x),(22,y)))
    regs=api.command('READ_REGS')
    # READ_REGS exposes AVR general registers as regs[].
    value=regs['regs'][24]
    if value:actual|=128>>i
   assert actual==expected,(flags,terrain,objects,actual,expected)
   cases.append(dict(flags=flags,terrain=terrain,objects=objects,mask=actual))
  report=dict(passed=True,cases=cases)
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()

if __name__=='__main__':main()

