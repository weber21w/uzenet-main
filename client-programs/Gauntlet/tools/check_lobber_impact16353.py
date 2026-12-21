"""Lobber movement and throwing versus original ROM instructions."""
import json,socket,subprocess,time,shutil,sys
import check_emulator
from check_emulator import Api,ROOT
OUT=ROOT/'default'
FIRMWARE=ROOT/sys.argv[1] if len(sys.argv)>1 else OUT
check_emulator.OUT=FIRMWARE

def main():
 d=ROOT/('build/ghost16353/impact-'+('c' if FIRMWARE!=OUT else 'asm'));d.mkdir(exist_ok=True)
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
  cases=[]
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  for hero,armour,timer,offset in itertools.product(range(4),(0,32),(0,5,6,67),(4,20)):
   m=original.copy()
   m[0x100:0x120]=[128]*32;m[0x300:0x380]=[0]*128;m[0x380:0x400]=[128]*128;m[0x400:0x480]=[0]*128
   m[0x400]=73;m[0x480]=112;m[0x500]=112;m[0x10e]=0;m[0x468]=21
   m[0x39:0x43]=[128]*10;m[0x39]=timer;m[0x43]=112+offset;m[0x4d]=116;m[0x2f]=104
   m[0x5f]=m[0x61]=60;m[0xc]=0;m[0xa6]=hero;m[0xa7]=128;m[0xac]=armour;m[0xaa]=0;m[0xb2]=100;m[0xb4]=0;m[0xf]=0
   put('SPIRAM',97088,bytes(m[:2048]));put('SPIRAM',120160,bytes(36));call('NesCache',((24,1),));put('SRAM',cache+512+56,bytes([60]))
   put('SPIRAM',96064,bytes(1024));put('SPIRAM',88384,bytes(3840));put('SPIRAM',11840,bytes(3840))
   for n,v,z in [('player_px',224,2),('player_py',224,2),('player_health',100,2),('player_count',1,1),('player_class',hero,1),('player_upgrades',armour,1),('player_invulnerable',0,1)]:write(n,v,z)
   m[0xc248]=m[0xc9b9]=0x60
   cpu=MPU(memory=m);cpu.pc=0xb0d6;cpu.sp=253;m[0x1fe:0x200]=[254,127]
   for _ in range(100000):
    if cpu.pc==0x7fff:break
    cpu.step()
   else:raise AssertionError(hex(cpu.pc))
   call('FireballsTick',((24,0),))
   native=api.memory('SPIRAM',97088,2048)
   actual=(read('player_health',2),native[0x39],native[0x2f]);expected=(m[0xb2]+256*m[0xb4],m[0x39],m[0x2f])
   assert actual==expected,((hero,armour,timer,offset),actual,expected)
   cases.append((hero,armour,timer,offset))
  report=dict(passed=True,cases=len(cases),scope='Original $b0d6 versus native lobber impact: all heroes, armour, airborne and landing collision windows, hit/miss and shot release.',binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
