"""Invisible enemy melee response versus original NES instructions."""
import json,socket,subprocess,time,shutil,sys
import check_emulator
from check_emulator import Api,ROOT
OUT=ROOT/'default'
FIRMWARE=ROOT/sys.argv[1] if len(sys.argv)>1 else OUT
check_emulator.OUT=FIRMWARE

def main():
 d=ROOT/('build/past14000/melee-'+('c' if FIRMWARE!=OUT else 'asm'));d.mkdir(exist_ok=True)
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
  import hashlib,struct
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  counts={};timing={}
  dst=sym['s240_pair_lut']&4095
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  import itertools
  original=list((ROOT/'build/scan13567/probe-13566-98fd-0.cpu').read_bytes())
  put('SPIRAM',88384,bytes(3840));put('SPIRAM',11840,bytes(3840));put('SPIRAM',92224,bytes(3840))
  cases=[]
  for hero,kind,hp,upgrade in itertools.product(range(4),(19,22,26),(1,3,129,131),(0,4)):
   slot=54;mem=original.copy()
   mem[0x100:0x120]=[128]*32;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
   mem[0x400+slot]=kind;mem[0x480+slot]=96;mem[0x500+slot]=64;mem[0x580+slot]=hp;mem[0x600+slot]=9;mem[0x10c]=slot
   mem[0x6e]=mem[0x6f]=0;mem[0x74]=slot;mem[0x73]=128;mem[0x76]=0;mem[0x81]=2
   mem[0xa6]=hero;mem[0xac]=upgrade;mem[0x26]=mem[0x2c]=0;mem[0x5f]=mem[0x61]=0
   put('SPIRAM',97088,bytes(mem[:2048]));put('SPIRAM',15808,bytes(mem[0x400:0x480]));call('NesCache',((24,1),))
   records=bytearray(1024);struct.pack_into('<6BH',records,slot*8,24,16,kind,0,hp,0 if hp&128 else 1,9);put('SPIRAM',96064,records)
   for name,value,size in (('player_count',1,1),('player_class',hero,1),('player_upgrades',upgrade,1),('interaction_work',0,1),('player_attack',0,1),('player_firing',0,1),('player_direction',2,1),('game_frame',mem[5]+mem[6]*256,2)):
    write(name,value,size)
   mem[0xc248]=mem[0xc9b9]=0x60
   cpu=MPU(memory=mem);cpu.pc=0x8c30;cpu.x=0;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(100000):
    if cpu.pc==0x7fff:break
    cpu.step()
   else:raise AssertionError(hex(cpu.pc))
   call('BumpMonster',((24,slot+1),));call('NesCache',((24,0),))
   got=struct.unpack('<6BH',api.memory('SPIRAM',96064+slot*8,8));state=api.memory('SPIRAM',97088,2048)
   case=dict(hero=hero,kind=kind,hp=hp,upgrade=upgrade)
   assert got[2]==mem[0x400+slot],(case,'kind',got[2],mem[0x400+slot])
   if got[2]:assert got[4]==mem[0x580+slot],(case,'hp',got[4],mem[0x580+slot])
   assert state[0x6e]==mem[0x6e],(case,'queue',state[0x6e],mem[0x6e])
   assert read('player_attack')==18 and mem[0x1b]==7 and mem[0xf]==128 and mem[0x600]==(1 if upgrade else 2),(case,'recovery',read('player_attack'),mem[0x1b],mem[0xf],mem[0x600])
   if hp&128:
    assert read('interaction_work')==0 and got[4]==hp and state[0x6e]==0,(case,'invisibility')
   cases.append(case)
  counts['cases']=len(cases)
  counts['scope']='Original $8c30 melee response versus BumpMonster: four heroes, normal/speed recovery, visible/invisible grunts, sorcerers and kind 26; damage, survival, queue and armed recovery.'
  report=dict(passed=True,**counts,timing=timing,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='timing'}))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
