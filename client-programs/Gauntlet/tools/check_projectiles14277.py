"""Kind-26 and invisible-enemy combat versus original NES instructions."""
import json,socket,subprocess,time,shutil,sys
import check_emulator
from check_emulator import Api,ROOT
OUT=ROOT/'default'
FIRMWARE=ROOT/sys.argv[1] if len(sys.argv)>1 else OUT
check_emulator.OUT=FIRMWARE

def main():
 d=ROOT/('build/past14000/projectiles-'+('c' if FIRMWARE!=OUT else 'asm'));d.mkdir(exist_ok=True)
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
  for enemy,hero,kind,hp,upgrade in itertools.product((False,True,2),range(4),(18,19,20,22,24,26),(1,3,129,131),(0,2)):
   if enemy and (hero or upgrade):continue
   slot=54;shot=7 if enemy else 8
   mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x300:0x380]=[0]*128;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
   mem[0x400]=73;mem[0x430]=26 if enemy==2 else 20;mem[0x400+slot]=kind;mem[0x480+slot]=96;mem[0x500+slot]=64;mem[0x580+slot]=hp;mem[0x600+slot]=9;mem[0x10c]=slot
   mem[0x39:0x43]=[128]*10;mem[0x39+shot]=2;mem[0x2f+shot]=48 if enemy else 0;mem[0x43+shot]=100;mem[0x4d+shot]=68
   mem[0x5f]=mem[0x61]=mem[0x0c]=0;mem[0x6e]=mem[0x6f]=0;mem[0xa6]=hero;mem[0xac]=upgrade;mem[0xaa]=0
   put('SPIRAM',97088,bytes(mem[:2048]));put('SPIRAM',15808,bytes(mem[0x400:0x480]));call('NesCache',((24,1),));put('SRAM',cache+512+56,bytes([0]))
   records=bytearray(1024);struct.pack_into('<6BH',records,slot*8,24,16,kind,0,hp,0 if hp&128 else 1,9);put('SPIRAM',96064,records)
   for name,value,size in (('player_count',1,1),('player_class',hero,1),('player_upgrades',upgrade,1),('interaction_work',0,1),('exit_next',0,1),('shot_hits',0,2),('player_health',0,2),('dead_players',3,1),('player_enabled',1,1),('player_px',122,2),('player_py',122,2),('monster_work_limit',0,1),('monster_paused',0,1),('player_transition',0,1),('room_frames',0,2),('door_group',0,1),('health_clock',40,1),('game_frame',1,2)):
    write(name,value,size)
   put('SRAM',sym['shots']&4095,(bytes(12) if enemy else struct.pack('<HHBB',196,134,2,10)+bytes(6)))
   put('SPIRAM',120160,(struct.pack('<HHBB',198,136,2,49)+bytes(30) if enemy else bytes(36)))
   # Execute the complete original collision pass; only audio is stubbed.
   mem[0xc248]=mem[0xc9b9]=0x60
   cpu=MPU(memory=mem);cpu.pc=0xb0d6;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(200000):
    if cpu.pc==0x7fff:break
    cpu.step()
   else:raise AssertionError(hex(cpu.pc))
   # Exercise the production inlined shot pass through MonstersTick, with
   # movement, actor dispatch, and unrelated interactions disabled.
   call('MonstersTick',((24,0),(25,0)))
   call('NesCache',((24,0),))
   got=struct.unpack('<6BH',api.memory('SPIRAM',96064+slot*8,8));state=api.memory('SPIRAM',97088,2048)
   alive=api.memory('SPIRAM',120165,1)[0]!=0 if enemy else api.memory('SRAM',(sym['shots']&4095)+5,1)[0]!=0
   result=dict(enemy=enemy,hero=hero,kind=kind,hp=hp,upgrade=upgrade,shot_alive=alive)
   assert alive==(mem[0x39+shot]!=128),(result,'shot',mem[0x39+shot])
   assert got[2]==mem[0x400+slot],(result,'kind',got[2],mem[0x400+slot])
   if got[2]:assert got[4]==mem[0x580+slot],(result,'hp',got[4],mem[0x580+slot])
   assert state[0x6e]==mem[0x6e],(result,'queue',state[0x6e],mem[0x6e])
   if alive:
    assert state[0x6e]==0 and got[4]==hp,(result,'pass-through')
    if not enemy:
     assert read('shot_hits',2)==0
     assert struct.unpack('<HHBB',api.memory('SRAM',sym['shots']&4095,6))==(198,134,2,9)
   cases.append(result)
  counts['cases']=len(cases)
  counts['scope']='Full original $b0d6 projectile collision versus native player/enemy shots; four heroes, strength upgrade, visible/invisible enemies, demon family immunity, Death immunity and kind-26 instant kills.'
  report=dict(passed=True,**counts,timing=timing,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='timing'}))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
