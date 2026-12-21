"""Switch-chain activation/order and queue gating versus original 6502 code."""
import hashlib,itertools,json,shutil,socket,subprocess,sys,time
import check_emulator
from check_emulator import Api,ROOT
FIRMWARE=ROOT/(sys.argv[1] if len(sys.argv)>1 else 'default')
check_emulator.OUT=FIRMWARE

def main():
 d=ROOT/'build/doors18799/native';d.mkdir(parents=True,exist_ok=True)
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
  rom=list((ROOT/'build/past18000/reference/probe-18798-c49a-38.cpu').read_bytes())
  def original(mem,pc,y=0):
   cpu=MPU(memory=mem,pc=pc);cpu.y=y;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(100000):
    if cpu.pc==0x7fff:return
    cpu.step()
   raise AssertionError(hex(cpu.pc))
  # Isolate the sound request; object unlink/free and draw-queue code run intact.
  rom[0xc248]=0x60
  cases=[]
  for kind,chain,queue in itertools.product((10,11,12),((8,23,41),(41,23,8),(23,8,41)),((0,0),(4,0),(5,0),(15,0),(1,14))):
   head,tail=queue;m=rom.copy();m[:2048]=bytes(2048)
   m[0x100:0x120]=[128]*32;m[0x380:0x400]=[128]*128
   m[0x65]=m[0x6a]=128;m[0x5c+kind]=chain[0];m[0x6e]=head;m[0x6f]=tail
   groups=bytearray(128)
   for i,slot in enumerate(chain):
    x=32+i*8;m[0x400+slot]=kind;m[0x480+slot]=x;m[0x500+slot]=32
    m[0x100+(x>>3)]=slot;m[0x580+slot]=chain[i+1] if i+1<len(chain) else 128;groups[slot]=1
   put('SPIRAM',97088,bytes(m[:2048]));put('SPIRAM',15808,bytes(m[0x400:0x480]))
   put('SPIRAM',15680,groups);call('NesCache',((24,1),))
   write('door_group',0);write('interaction_work',0)
   original(m,0x85b6,chain[1]);call('Touch',((24,chain[1]+1),))
   assert read('door_cursor')==m[0x6a] and read('door_group')==1,(kind,chain,'activation',read('door_cursor'),m[0x6a])
   removed=[]
   for step in range(len(chain)):
    before=m[0x6a];original(m,0xae61);call('OpenNextDoor');call('NesCache',((24,0),))
    native=api.memory('SPIRAM',97088,2048)
    assert read('door_cursor')==m[0x6a],(kind,chain,queue,step,'cursor',read('door_cursor'),m[0x6a])
    for a,b,label in ((0x65,0x66,'free'),(0x6e,0x70,'queue'),(0x100,0x120,'columns'),(0x380,0x400,'links')):
     assert native[a:b]==bytes(m[a:b]),(kind,chain,queue,step,label,list(native[a:b]),m[a:b])
    assert api.memory('SPIRAM',15808,128)==bytes(m[0x400:0x480]),(kind,chain,queue,step,'kinds')
    if m[0x6a]==before:break
    removed.append(before)
    if m[0x6a]>=128:assert read('door_group')==0;break
   cases.append(dict(kind=kind,chain=chain,queue=queue,removed=removed,next=m[0x6a]))
  report=dict(passed=True,cases=len(cases),samples=cases,binary_sha256=hashlib.sha256((FIRMWARE/'GAUNT128.UZE').read_bytes()).hexdigest(),scope='Three switch colors, ascending/descending/permuted chains, activation from a non-head switch, queue thresholds and unsigned queue wrap; native activation/removal versus ROM. Wall adjacency is covered by the full replay.')
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='samples'}))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()

if __name__=='__main__':main()
