"""Repellent pickup, pursuit and expiry versus original NES instructions."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/repellent-native';d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL000.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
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
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  off=json.loads((OUT/'level1.json').read_text())['regions']
  off['LEVEL_INTERACTION']=11840
  off['LEVEL_MAP']=4128
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def step(mask=0):
   api.command(f'SET_INPUT 0 {mask} 20');api.command('STEP_INTO');run('gauntlet_update_begin');run('gauntlet_frame_ready')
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
  import sys,hashlib,itertools
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=list((ROOT/'build/monsters/mapped.cpu').read_bytes())
  prg=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()[16:]
  for start,end in ((0x827a,0x82c6),(0x8fc0,0x9840)):
   assert bytes(original[start:end])==prg[8192+start-0x8000:8192+end-0x8000]
  def rom(mem,pc,x=0,y=0,a=0):
   cpu=MPU(memory=mem);cpu.pc=pc;cpu.x=x;cpu.y=y;cpu.a=a;cpu.sp=253
   mem[0x1fe:0x200]=[254,127]
   for _ in range(100000):
    if cpu.pc==0x7fff:return
    cpu.step()
   raise AssertionError(hex(cpu.pc))
  # Exercise the compiled size-saving helpers, not a Python copy.
  for bit in range(256):
   call('GameBit',((24,bit),))
   assert api.command('READ_REGS')['regs'][24]==((1<<bit)&255),('bit',bit)
  for y in (-1,0,1):
   for x in (-1,0,1):
    call('Facing',((24,x&255),(22,y&255)))
    expected={(0,0):4,(0,1):0,(1,1):1,(1,0):2,(1,-1):3,(0,-1):4,(-1,-1):5,(-1,0):6,(-1,1):7}[x,y]
    assert api.command('READ_REGS')['regs'][24]==expected,('facing',x,y)
  for direction,free in itertools.product(range(8),range(256)):
   mem=original.copy();cpu=MPU(memory=mem);cpu.pc=0x8fff;cpu.a=free;cpu.x=direction
   for _ in range(100):
    if cpu.pc==0x9013:break
    cpu.step()
   else:raise AssertionError(hex(cpu.pc))
   call('ClearDirection',((24,free),(22,direction)))
   assert api.command('READ_REGS')['regs'][24]==mem[0x87],('direction mask',direction,free)
  for name in ('LEVEL_BASE_MAP','LEVEL_BASE_ATTR','LEVEL_BLOCKED','LEVEL_MAP','LEVEL_OCCUPANCY'):
   put('SPIRAM',off[name],bytes(3840))
  cases=[]
  for active,kind,(px,py),wall in itertools.product((0,1),(18,19,20,22,24,25),((120,120),(160,120),(200,120),(120,160),(160,160),(200,160),(120,200),(160,200),(200,200)),(False,True)):
   slot=10;mem=original.copy()
   mem[0x100:0x120]=[128]*32;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
   mem[0x300:0x380]=[255 if wall else 0]*128
   mem[0x75]=mem[0x73]=slot;mem[0x400+slot]=kind;mem[0x480+slot]=mem[0x500+slot]=80
   mem[0x580+slot]=1;mem[0x600+slot]=0;mem[0x100+10]=slot
   mem[0x480]=px//2;mem[0x500]=py//2;mem[0xa5]=0;mem[0xa6]=3;mem[0xa7]=128
   mem[0xaa]=active*2;mem[0xac]=0;mem[0xb2]=244;mem[0xb4]=1;mem[5]=mem[6]=mem[0x9d]=mem[0x9e]=0;mem[0xc6]=0;mem[0x6e]=0
   put('SPIRAM',97088,bytes(mem[:2048]));call('NesCache',((24,1),))
   put('SPIRAM',off['LEVEL_ACTORS'],bytes(1024))
   put('SPIRAM',off['LEVEL_ACTORS']+slot*8,struct.pack('<6BH',20,20,kind,0,1,1,0))
   put('SPIRAM',off['LEVEL_OBJECT_KIND']+slot,bytes([kind]))
   put('SPIRAM',120160,bytes(36))
   for name,value,size in [('player_count',1,1),('player_enabled',1,1),('player_health',500,2),('player_px',px,2),('player_py',py,2),('player_invulnerable',0,1),('player_class',3,1),('player_upgrades',0,1),('player_repellent',active,1),('game_frame',0,2)]:
    write(name,value,size)
   write('previous',0,2);write('player2_buttons',0,2)
   rom(mem,0x8fc0,y=slot);call('NativeActor',((24,0),(22,slot)))
   actual=api.memory('SPIRAM',off['LEVEL_ACTORS']+slot*8,8)
   expected=[mem[0x480+slot]//4,mem[0x500+slot]//4,mem[0x580+slot]]
   assert [actual[0],actual[1],actual[4]]==expected,('movement',active,kind,px,py,wall,list(actual),expected)
   assert read('player_health',2)==mem[0xb2]+256*mem[0xb4],('contact',active,kind,px,py,wall)
   cases.append([active,kind,px,py,wall])
  pickups=[]
  for prior in (0,1,10,244,245,246,255):
   mem=original.copy();slot=20;mem[0x15]=prior;mem[0xaa]=0
   # Enter the native pickup branch, preserving CMP #$37's carry.
   rom(mem,0x827a,y=slot,a=0x37)
   put('SPIRAM',off['LEVEL_OBJECT_KIND']+slot,bytes([0x37]))
   write('interaction_work',0);write('player_repellent',0);write('player_repellent_time',prior)
   call('Touch',((24,slot+1),))
   assert read('player_repellent_time')==mem[0x15] and read('player_repellent')==bool(mem[0xaa]&2)
   assert api.memory('SPIRAM',off['LEVEL_OBJECT_KIND']+slot,1)==bytes([0])
   pickups.append([prior,mem[0x15]])
  timers=[]
  for clock,phase,timer in itertools.product((0,1,30),(0,1,7,8),(0,1,2,255)):
   mem=original.copy();mem[9]=clock;mem[5]=phase;mem[0xa5]=0;mem[0xa6]=3;mem[0xa7]=128
   mem[0x0f]=0;mem[0xaa]=2;mem[0x15]=timer;mem[0xb2]=244;mem[0xb4]=1
   rom(mem,0x9831)
   write('player_health',500,2);write('player_exit',0);write('player_teleport',0)
   write('player_repellent',1);write('player_repellent_time',timer)
   write('health_clock',clock);write('game_frame',phase,2)
   call('HealthTick',((24,0),))
   actual=[read('player_repellent'),read('player_repellent_time'),read('health_clock')]
   expected=[int(bool(mem[0xaa]&2)),mem[0x15],mem[9]]
   assert actual==expected,('expiry',clock,phase,timer,actual,expected)
   timers.append([clock,phase,timer])
  write('player_repellent',1);write('player_repellent_time',11)
  call('PlayerSwap');write('player_repellent',1);write('player_repellent_time',7);call('PlayerSwap')
  canary=bytes(range(64));put('SPIRAM',120160,canary)
  call('MonstersSave');write('player_repellent',0);write('player_repellent_time',0)
  call('PlayerSwap');write('player_repellent',0);write('player_repellent_time',0);call('PlayerSwap')
  call('MonstersLoad')
  assert [read('player_repellent'),read('player_repellent_time')]==[1,11]
  call('PlayerSwap');assert [read('player_repellent'),read('player_repellent_time')]==[1,7];call('PlayerSwap')
  assert api.memory('SPIRAM',120160,64)==canary,'State snapshot overlaps projectile pool'
  report=dict(passed=True,bit_cases=256,facing_cases=9,direction_masks=2048,movement_cases=len(cases),pickup_cases=pickups,timer_cases=len(timers),two_player_swap_and_snapshot=True,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
