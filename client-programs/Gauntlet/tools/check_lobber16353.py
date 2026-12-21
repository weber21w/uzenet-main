"""Lobber movement and throwing versus original ROM instructions."""
import json,socket,subprocess,time,shutil,sys
import check_emulator
from check_emulator import Api,ROOT
OUT=ROOT/'default'
FIRMWARE=ROOT/sys.argv[1] if len(sys.argv)>1 else OUT
check_emulator.OUT=FIRMWARE

def main():
 d=ROOT/('build/ghost16353/lobber-'+('c' if FIRMWARE!=OUT else 'asm'));d.mkdir(exist_ok=True)
 for pattern in ('GAUNT128.UZE','LVL000.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 shutil.copy2(FIRMWARE/'GAUNT128.UZE',d/'GAUNT128.UZE')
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
  import hashlib,struct,itertools
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=list((ROOT/'build/ghost16353/probe-16351-8fc0-104.cpu').read_bytes())
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  cases=[];slot=12;pointer=(sym['s240_pair_lut']&4095)+200
  for ox,oy,free,fast,repel,blocked in itertools.product((-44,-28,0,28,44),(-36,0,36),(False,True),(False,True),(False,True),(False,True)):
   m=original.copy();mx=my=112;px=mx+ox;py=my+oy
   m[0x100:0x120]=[128]*32;m[0x300:0x380]=[255 if blocked else 0]*128;m[0x380:0x400]=[128]*128;m[0x400:0x480]=[0]*128;m[0x600:0x680]=[0]*128
   m[0x100+(mx>>3)]=slot;m[0x400+slot]=21;m[0x480+slot]=mx;m[0x500+slot]=my;m[0x580+slot]=2
   m[0x480]=px;m[0x500]=py;m[0xa6]=3;m[0xa7]=128;m[0xaa]=2 if repel else 0;m[0xc6]=8 if fast else 0
   m[0x75]=m[0x73]=slot;m[0x6e]=m[0x6f]=0;m[0x39:0x3d]=[128 if free else 30]*4
   m[0x5f:0x63]=[60,0,60,0]
   put('SPIRAM',97088,bytes(m[:2048]));put('SPIRAM',15808,bytes(m[0x400:0x480]));call('NesCache',((24,1),))
   put('SPIRAM',96064,bytes(1024));put('SPIRAM',92224,bytes(3840));put('SPIRAM',88384,bytes([int(blocked)])*3840);put('SPIRAM',11840,bytes(3840))
   record=struct.pack('<6BH',mx//4,my//4,21,0,2,1,0);put('SPIRAM',96064+slot*8,record);put('SRAM',pointer,record)
   for n,v,z in [('player_px',px*2,2),('player_py',py*2,2),('player_enabled',1,1),('player_repellent',int(repel),1)]:write(n,v,z)
   m[0xc248]=0x60
   cpu=MPU(memory=m);cpu.pc=0x8fc0;cpu.y=slot;cpu.sp=253;m[0x1fe:0x200]=[254,127]
   for _ in range(100000):
    if cpu.pc==0x7fff:break
    cpu.step()
   else:raise AssertionError(hex(cpu.pc))
   call('Move',((24,slot),(22,pointer&255),(23,pointer>>8)));call('NesCache',((24,0),))
   native=api.memory('SPIRAM',97088,2048);actor=api.memory('SPIRAM',96064+slot*8,8)
   actual=(actor[0]*4,actor[1]*4,native[0x600+slot],native[0x6e]);expected=(m[0x480+slot],m[0x500+slot],m[0x600+slot],m[0x6e])
   case=(ox,oy,free,fast,repel,blocked)
   assert actual==expected,(case,actual,expected)
   for base in (0x25,0x2f,0x39,0x43,0x4d,0x57,0x5b):assert native[base:base+4]==bytes(m[base:base+4]),(case,hex(base),list(native[base:base+4]),m[base:base+4])
   assert native[0x100:0x120]==bytes(m[0x100:0x120]) and native[0x380:0x400]==bytes(m[0x380:0x400]),(case,'object links')
   cases.append(case)
  report=dict(passed=True,cases=len(cases),scope='Original full lobber dispatch versus native Move: approach, retreat, throwing ring, four quadrants, occupied/free shot pool, speed flag, repellent and blocked terrain; position, timer, queue, shot arrays and object links.',binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
