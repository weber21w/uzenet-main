"""Differential actor-probe, list-write-through, and wrapped row checks."""
import json,socket,subprocess,time,shutil,sys
import check_emulator
from check_emulator import Api,ROOT
OUT=ROOT/'default'
FIRMWARE=ROOT/sys.argv[1] if len(sys.argv)>1 else OUT
check_emulator.OUT=FIRMWARE

def main():
 d=ROOT/('build/asm-scan/native-'+('c' if FIRMWARE!=OUT else 'asm'));d.mkdir(exist_ok=True)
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
  walls=bytes(rng.randrange(256) for _ in range(528));put('SPIRAM',97088+0x300,walls)
  for i in range(128):
   x=rng.randrange(256);y=rng.randrange(256)
   actual,cycles=invoke('TerrainAt',((24,x),(22,y)))
   assert actual==walls[(y>>1)*4+(x>>4)]&(1<<((x>>1)&7)),(x,y,actual)
   timing.setdefault('TerrainAt',[]).append(cycles)
  counts['terrain_cases']=128
  raw=bytes(rng.randrange(256) for _ in range(3840));base=20000;put('SPIRAM',65536+base,raw)
  dst=sym['s240_pair_lut']&4095
  for cell in [row*64+x for row in (0,59) for x in (0,1,30,60,61,62,63)]:
   for n in (1,2,3,8,31):
    put('SRAM',dst,bytes([165])*40)
    _,cycles=invoke('ReadWorldRow',((24,base&255),(25,base>>8),(22,cell&255),(23,cell>>8),(20,dst&255),(21,dst>>8),(18,n)))
    first=min(n,64-(cell&63));expected=raw[cell:cell+first]+raw[cell&~63:(cell&~63)+n-first]
    assert api.memory('SRAM',dst,40)==expected+bytes([165])*(40-n),(cell,n)
    timing.setdefault('ReadWorldRow',[]).append(cycles)
  counts['wrapped_row_cases']=70
  mem=bytearray(2048);mem[0x100:0x120]=bytes([128])*32;mem[0x380:0x400]=bytes([128])*128
  actors=bytearray(1024);moving={3,18,19,20,22,24,25}
  for slot in range(128):
   kind=(3,18,19,20,21,22,24,25,47,50,53,0)[slot%12]
   x=(slot*23)%256;y=(slot*17)%256;mem[0x480+slot]=x;mem[0x500+slot]=y;mem[0x400+slot]=kind
   actors[slot*8]=((x//4)+1)&63
   ox=actors[slot*8]*4 if kind in moving else x
   col=ox>>3;mem[0x380+slot]=mem[0x100+col];mem[0x100+col]=slot
  put('SPIRAM',97088,mem);put('SPIRAM',96064,actors);call('NesCache',((24,1),))
  def contact(x,y,skip):
   for col in (x>>3,((x>>3)-1)&31):
    slot=mem[0x100+col]
    while slot<128:
     kind=mem[0x400+slot];ox=actors[slot*8]*4 if kind in moving else mem[0x480+slot]
     if slot>=2 and slot+1!=skip and ((y-mem[0x500+slot])&255)<9 and x>=ox and ((x-ox)&255)<(5 if kind==53 else 9):return slot+1
     slot=mem[0x380+slot]
   return 0
  cases=[]
  for slot in (0,1,2,10,31,53,63,64,65,90,100,126,127):
   kind=mem[0x400+slot];ox=actors[slot*8]*4 if kind in moving else mem[0x480+slot];oy=mem[0x500+slot]
   for dx,dy in ((0,0),(4,0),(5,0),(8,0),(9,0),(0,8),(0,9),(-1,0)):
    for skip in (0,slot+1):cases.append(((ox+dx)&255,(oy+dy)&255,skip))
  cases += [(rng.randrange(256),rng.randrange(256),rng.randrange(129)) for _ in range(128)]
  for x,y,skip in cases:
   actual,cycles=invoke('ContactAt',((24,x),(22,y),(20,skip)))
   assert actual==contact(x,y,skip),(x,y,skip,actual,contact(x,y,skip))
   timing.setdefault('ContactAt',[]).append(cycles)
  counts['contact_cases']=len(cases)
  # First/middle/last removal, missing target, empty columns, player slots,
  # both half-page cache bands; compare SPI and cached links after each.
  for slot in [*range(128),*range(128)]:
   kind=mem[0x400+slot];ox=actors[slot*8]*4 if kind in moving else mem[0x480+slot];x=ox>>2
   a=0x100+(x>>1)
   while mem[a]<128:
    if mem[a]==slot:mem[a]=mem[0x380+slot];break
    a=0x380+mem[a]
   _,cycles=invoke('ObjectUnlink',((24,slot),(22,x)))
   assert api.memory('SPIRAM',97088+0x100,32)==mem[0x100:0x120]
   assert api.memory('SPIRAM',97088+0x380,128)==mem[0x380:0x400]
   assert api.memory('SRAM',cache+768,32)==mem[0x100:0x120]
   assert api.memory('SRAM',cache,64)+api.memory('SRAM',cache+256,64)==mem[0x380:0x400]
   timing.setdefault('ObjectUnlink',[]).append(cycles)
  counts['unlink_cases']=256
  report=dict(passed=True,**counts,timing=timing,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='timing'}))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
