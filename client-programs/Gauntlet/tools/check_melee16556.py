"""Check melee damage and generator redraw rules in both compatibility modes."""
import json,socket,subprocess,time,shutil,sys
import check_emulator
from check_emulator import Api,ROOT
OUT=ROOT/'default'
FIRMWARE=ROOT/sys.argv[1] if len(sys.argv)>1 else OUT
check_emulator.OUT=FIRMWARE

def main():
 d=ROOT/('build/demon16556/melee-'+('tas' if FIRMWARE!=OUT else 'normal'));d.mkdir(exist_ok=True)
 for pattern in ('GAUNT128.UZE','LVL000.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in FIRMWARE.glob(pattern):shutil.copy2(p,d/p.name)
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
  original=list((ROOT/'build/demon16556/probe-16555-8c92-0.cpu').read_bytes())
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  cases=[];slot=11;compat=sym['gauntlet_tas_compat']
  for hero,selector,phase,kind in itertools.product(range(4),range(8),(0,1),(20,33)):
   m=original.copy();m[0x100:0x120]=[128]*32;m[0x380:0x400]=[128]*128;m[0x400:0x480]=[0]*128
   m[0x10a]=slot;m[0x400+slot]=kind;m[0x480+slot]=80;m[0x500+slot]=80;m[0x580+slot]=3;m[0x600+slot]=0
   m[0xa6]=hero;m[0xac]=16 if selector&4 else 0;m[0x26]=selector|16;m[0x2c]=6;m[0x73]=128 if compat else 0;m[0x74]=slot;m[0x6e]=m[0x6f]=0;m[0x65]=100;m[5]=phase
   put('SPIRAM',97088,bytes(m[:2048]));put('SPIRAM',15808,bytes(m[0x400:0x480]));call('NesCache',((24,1),))
   record=struct.pack('<6BH',20,20,kind,0,3,1,0);put('SPIRAM',96064+slot*8,record)
   for n,v,z in [('player_count',1,1),('player_class',hero,1),('player_upgrades',m[0xac],1),('player_attack',0,1),('player_firing',0,1),('interaction_work',0,1),('game_frame',phase,2)]:write(n,v,z)
   m[0xc248]=0x60
   cpu=MPU(memory=m);cpu.pc=0x8c70;cpu.y=slot;cpu.sp=253;m[0x1fe:0x200]=[254,127]
   for _ in range(100000):
    if cpu.pc==0x7fff:break
    cpu.step()
   else:raise AssertionError(hex(cpu.pc))
   call('BumpMonster',((24,slot+1),));call('NesCache',((24,0),))
   native=api.memory('SPIRAM',97088,2048);actor=api.memory('SPIRAM',96064+slot*8,8)
   actual=(actor[2],actor[4] if actor[2] else 0,native[0x6e]);expected=(m[0x400+slot],m[0x580+slot] if m[0x400+slot] else 0,m[0x6e])
   case=(hero,selector,phase,kind)
   assert actual==expected,(case,actual,expected)
   cases.append(case)
  report=dict(passed=True,cases=len(cases),tas_compat=bool(compat),scope='Original melee entry versus native BumpMonster: all heroes, eight selector values, both frame parities, demons and generators; health, kind, queue. Normal mode uses the intended player index in the ROM oracle.',binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
