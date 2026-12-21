"""Potion dispatch versus NES $9a15 and input priority versus $869f."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/potion7492-native';d.mkdir(exist_ok=True)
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
  original=list((ROOT/'build/move7492/probe-7491-98fd-8.cpu').read_bytes());cases=[]
  def execute(mem,pc,x=0,y=0):
   cpu=MPU(memory=mem);cpu.pc=pc;cpu.x=x;cpu.y=y;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(100000):
    if cpu.pc==0x7fff:return
    cpu.step()
   raise AssertionError(hex(cpu.pc))
  variants=[(kind,hp) for kind in (18,19,20,22) for hp in (1,2,3)]+[(22,hp) for hp in (129,130,131)]+[(24,20),(25,8),(25,131)]+[(kind,(kind-28)%3+1) for kind in (*range(28,37),40,41,42)]
  for hero,upgrade,(kind,hp) in itertools.product(range(4),(0,8),variants):
   slot=40;mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x300:0x380]=[0]*128;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
   mem[0x75]=128;mem[0x73]=slot;mem[0x400+slot]=kind;mem[0x480+slot]=80;mem[0x500+slot]=80;mem[0x580+slot]=hp;mem[0x600+slot]=0;mem[0x100+10]=slot;mem[0x65]=100;mem[4]=64|hero|upgrade;mem[0x6e]=mem[0x6f]=0
   put('SPIRAM',97088,bytes(mem[:2048]));call('NesCache',((24,1),));write('bomb_class',hero|(upgrade>>1))
   put('SPIRAM',off['LEVEL_ACTORS']+slot*8,struct.pack('<6BH',20,20,kind,0,hp,1,0))
   execute(mem,0x9a15,y=slot)
   call('NativeActor',((24,2),(22,slot)));call('NesCache',((24,0),))
   actor=api.memory('SPIRAM',off['LEVEL_ACTORS']+slot*8,8);state=api.memory('SPIRAM',97088,2048)
   case=(hero,upgrade,kind,hp)
   assert actor[2]==mem[0x400+slot] and (not actor[2] or actor[4]==mem[0x580+slot]),('effect',case,list(actor),mem[0x400+slot],mem[0x580+slot])
   assert state[0x6e]==mem[0x6e],('queue',case,state[0x6e],mem[0x6e])
   assert state[0x65]==mem[0x65] and state[0x100:0x120]==bytes(mem[0x100:0x120]) and state[0x380:0x400]==bytes(mem[0x380:0x400]),('links',case)
   cases.append(dict(input=case,kind=actor[2],hp=actor[4],queue=state[0x6e]))
  # Potion input suppresses BOTH directional movement and fire, independently
  # of inventory, held-edge, an in-flight sweep or the stunned state.
  input_cases=[]
  for name in ('LEVEL_BASE_MAP','LEVEL_BASE_ATTR','LEVEL_BLOCKED','LEVEL_OCCUPANCY','LEVEL_INTERACTION'):put('SPIRAM',off[name],bytes(3840))
  for hero,upgrade,bombs,held,active,stun,fire in itertools.product(range(4),(0,8),(0,2),(0,1),(0,1),(0,1),(0,1)):
   mem=original.copy();mem[4]=64 if active else 0;mem[0x86]=9;mem[0xa6]=hero;mem[0xac]=upgrade;mem[0xb0]=bombs;mem[0x9d]=64|6|(128 if fire else 0);mem[0x9f]=64 if held else 0
   put('SPIRAM',97088,bytes(mem[:2048]));call('NesCache',((24,1),))
   for name,value,size in [('player_class',hero,1),('player_upgrades',upgrade,1),('player_bombs',bombs,1),('bomb_held',held,1),('bomb_cursor',0 if active else 128,1),('player_health',500,2),('player_enabled',1,1),('player_count',1,1),('player_px',160,2),('player_py',160,2),('player_x',20,1),('player_y',20,1),('player_attack',248 if stun else 0,1),('player_transition',0,1),('player_teleport',0,1),('interaction_work',0,1),('room_frames',0,2)]:write(name,value,size)
   put('SRAM',sym['shots'],bytes(12))
   execute(mem,0x9b96)
   # Uzebox BTN_B=1, DOWN=32, LEFT=64, A=256.
   buttons=1|32|64|(256 if fire else 0)
   call('PlayerTick',((24,buttons&255),(25,buttons>>8),(22,0)));call('NesCache',((24,0),))
   state=api.memory('SPIRAM',97088,2048);case=(hero,upgrade,bombs,held,active,stun,fire)
   assert read('player_px',2)==160 and read('player_py',2)==160 and not api.memory('SRAM',sym['shots'],6)[5],('input priority',case)
   assert read('player_bombs')==mem[0xb0] and state[4]==mem[4] and state[0x86]==mem[0x86],('activation',case,read('player_bombs'),mem[0xb0],state[4],mem[4])
   if mem[0xb0]<bombs:assert read('bomb_class')==hero|(upgrade>>1)
   input_cases.append(case)
  report=dict(passed=True,cases=cases,input_cases=input_cases,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),scope='ROM $9a15 potion effects, including untouched-generator draw queue and death/slime removal; ROM $9b96 activation with native held-button movement/fire suppression, all heroes and magic upgrade states.')
  (ROOT/'build/potion7492-native.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'ROM potion cases and',len(input_cases),'input cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
