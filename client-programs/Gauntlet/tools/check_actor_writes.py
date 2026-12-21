"""Differential occupancy and actor write-through checks."""
import json,socket,subprocess,time,shutil,sys
import check_emulator
from check_emulator import Api,ROOT
OUT=ROOT/'default'
FIRMWARE=ROOT/sys.argv[1] if len(sys.argv)>1 else OUT
check_emulator.OUT=FIRMWARE

def main():
 d=ROOT/('build/asm-writes/native-'+('c' if FIRMWARE!=OUT else 'asm'));d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL000.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 shutil.copy2(FIRMWARE/'GAUNT128.UZE',d/'GAUNT128.UZE')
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
  sym={v[2]:int(v[0],16) for line in (FIRMWARE/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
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
  import random,hashlib,struct
  rng=random.Random(719)
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  saved={r:(r*11+3)&255 for r in [*range(2,18),28,29]}
  def invoke(name,args):
   redirect(name)
   for r,v in saved.items():api.command(f'WRITE_REG R{r} {v}')
   for r,v in args:api.command(f'WRITE_REG R{r} {v}')
   begin=api.command('READ_REGS')['cycle'];redirect('PlayerOtherClass');regs=api.command('READ_REGS')
   assert regs['regs'][1]==0 and all(regs['regs'][r]==v for r,v in saved.items()),(name,'ABI')
   return regs['regs'][24],regs['cycle']-begin
  counts={};timing={}
  dst=sym['s240_pair_lut']&4095
  base=92224
  occupancy=bytearray([165])*(257*64+2)
  put('SPIRAM',base-1,occupancy)
  cases=[(x,y,v) for x in (0,1,62,63,64,255) for y in (0,1,59,60,63,64,254,255) for v in (0,129,255)]
  for x,y,v in cases:
   _,cycles=invoke('Occupy',((24,x),(22,y),(20,v)))
   for r in range(2):
    for c in range(2):occupancy[1+(y+r)*64+((x+c)&63)]=v
   start=y*64
   assert api.memory('SPIRAM',base-1+start,130)==occupancy[start:start+130],(x,y,v)
   timing.setdefault('Occupy',[]).append(cycles)
  assert api.memory('SPIRAM',base-1,len(occupancy))==occupancy
  counts['occupancy_cases']=len(cases)
  records=bytearray(rng.randrange(256) for _ in range(1024))
  mem=bytearray(rng.randrange(256) for _ in range(2048))
  kinds=bytearray(rng.randrange(256) for _ in range(128))
  put('SPIRAM',96064,records);put('SPIRAM',97088,mem);put('SPIRAM',15808,kinds)
  call('NesCache',((24,1),))
  cached=bytearray(api.memory('SRAM',cache,2048))
  count=0
  for live in (False,True):
   for same_y in (False,True):
    for slot in range(128):
     record=bytearray(rng.randrange(256) for _ in range(8));record[2]=18 if live else 0
     y=record[1]*4&255;band=(slot>>6)*256+(slot&63)
     cached[1024+band]=y if same_y else y^1
     # Deliberately stale SPI verifies unchanged cached Y skips write-through.
     mem[0x500+slot]=y^128
     put('SPIRAM',97088+0x500+slot,mem[0x500+slot:0x501+slot])
     put('SRAM',cache+1024+band,cached[1024+band:1025+band])
     put('SRAM',dst,bytes([165])+record+bytes([165]))
     _,cycles=invoke('Put',((24,slot),(22,(dst+1)&255),(23,(dst+1)>>8)))
     records[slot*8:slot*8+8]=record;kinds[slot]=record[2];mem[0x400+slot]=record[2]
     if not same_y:mem[0x500+slot]=y
     cached[1024+band]=y;cached[1536+band]=record[6] if live else 0
     assert api.memory('SPIRAM',96064,1024)==records,(slot,live,same_y,'records')
     assert api.memory('SPIRAM',97088,2048)==mem,(slot,live,same_y,'NES')
     assert api.memory('SPIRAM',15808,128)==kinds,(slot,live,same_y,'kinds')
     assert api.memory('SRAM',cache,2048)==cached,(slot,live,same_y,'cache')
     assert api.memory('SRAM',dst,10)==bytes([165])+record+bytes([165]),'source mutation'
     timing.setdefault('Put',[]).append(cycles);count+=1
  counts['put_cases']=count
  report=dict(passed=True,**counts,timing=timing,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='timing'}))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
