"""Differential perimeter mask and actor record loader checks."""
import json,socket,subprocess,time,shutil,sys
import check_emulator
from check_emulator import Api,ROOT
OUT=ROOT/'default'
FIRMWARE=ROOT/sys.argv[1] if len(sys.argv)>1 else OUT
check_emulator.OUT=FIRMWARE

def main():
 d=ROOT/('build/asm-perimeter/native-'+('c' if FIRMWARE!=OUT else 'asm'));d.mkdir(exist_ok=True)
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
  mem=bytearray(2048);mem[0x100:0x120]=bytes([128])*32;mem[0x380:0x400]=bytes([128])*128
  actors=bytearray(1024);moving={3,18,19,20,22,24,25}
  for slot in range(128):
   kind=(3,18,19,20,21,22,24,25,47,50,53,0)[slot%12]
   x=(slot*23)%256;y=(slot*17)%256;mem[0x480+slot]=x;mem[0x500+slot]=y;mem[0x400+slot]=kind
   actors[slot*8]=((x//4)+1)&63
   ox=actors[slot*8]*4 if kind in moving else x
   col=ox>>3;mem[0x380+slot]=mem[0x100+col];mem[0x100+col]=slot
  put('SPIRAM',97088,mem);put('SPIRAM',96064,actors);call('NesCache',((24,1),))
  offsets=(0x00,0x10,0x20,0x30,0x40,0x01,0x41,0x02,0x42,0x03,0x43,0x04,0x14,0x24,0x34,0x44)
  bits=(32,48,56,24,8,96,12,224,14,192,6,128,129,131,3,2)
  def mask(x,y,skip):
   blocked=0
   for offset,bit in zip(offsets,bits):
    xx=(x+(offset>>4)-2)&63;yy=(y+(offset&15)-2)&63
    hit=0
    if not ((xx|yy)&1):hit=mem[0x300+(yy>>1)*4+(xx>>4)]&(1<<((xx>>1)&7))
    if not hit:
     slot=mem[0x100+(xx>>1)]
     while slot<128:
      if slot>=2 and slot!=skip and mem[0x500+slot]&252==yy*4:
       kind=mem[0x400+slot];ox=(actors[slot*8]*4 if kind in moving else mem[0x480+slot])>>2
       if ox==xx:hit=kind;break
      slot=mem[0x380+slot]
    if hit:blocked|=bit
   return blocked^255
  cases=[(x,y,s) for x in (0,1,2,31,62,63) for y in (0,1,2,31,62,63) for s in (2,127)]
  cases += [(rng.randrange(64),rng.randrange(64),rng.randrange(128)) for _ in range(160)]
  for terrain in (False,True):
   mem[0x300:0x380]=bytes(rng.randrange(256) if terrain else 0 for _ in range(128))
   put('SPIRAM',97088+0x300,mem[0x300:0x380])
   for x,y,skip in cases:
    actual,cycles=invoke('MoveMask',((24,x),(22,y),(20,skip)))
    assert actual==mask(x,y,skip),(x,y,skip,actual,mask(x,y,skip))
    timing.setdefault('MoveMask',[]).append(cycles)
  counts['perimeter_cases']=2*len(cases)
  # Two anchors at the same point: a matching kind-zero record must end
  # that list search, not fall through to the nonzero record behind it.
  shadow_cases=0
  for offset in offsets:
   for empty_first in (False,True):
    mem=bytearray(2048);mem[0x100:0x120]=bytes([128])*32;mem[0x380:0x400]=bytes([128])*128
    xx=(31+(offset>>4)-2)&63;yy=(31+(offset&15)-2)&63
    mem[0x400+63]=0;mem[0x400+64]=21
    for slot in (63,64):mem[0x480+slot]=xx*4;mem[0x500+slot]=yy*4+3
    first,second=(63,64) if empty_first else (64,63)
    mem[0x100+(xx>>1)]=first;mem[0x380+first]=second
    put('SPIRAM',97088,mem);call('NesCache',((24,1),))
    for skip in (0,63,64,127):
     actual,cycles=invoke('MoveMask',((24,31),(22,31),(20,skip)))
     assert actual==mask(31,31,skip),(offset,empty_first,skip,actual,mask(31,31,skip))
     shadow_cases+=1
  counts['shadow_and_exclusion_cases']=shadow_cases
  for live in (False,True):
   records=bytearray(rng.randrange(256) for _ in range(1024))
   for slot in range(128):records[slot*8+2]=18 if live else 0
   put('SPIRAM',96064,records)
   timers=bytes(rng.randrange(256) for _ in range(128))
   put('SPIRAM',97088+0x600,timers);call('NesCache',((24,1),))
   for slot in range(128):
    put('SRAM',dst,bytes([165])*10)
    _,cycles=invoke('Get',((24,slot),(22,(dst+1)&255),(23,(dst+1)>>8)))
    expected=records[slot*8:slot*8+8]
    if live:expected[6:8]=bytes([timers[slot],0])
    assert api.memory('SRAM',dst,10)==bytes([165])+expected+bytes([165]),(slot,live)
    timing.setdefault('Get',[]).append(cycles)
  counts['get_cases']=256
  report=dict(passed=True,**counts,timing=timing,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='timing'}))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
