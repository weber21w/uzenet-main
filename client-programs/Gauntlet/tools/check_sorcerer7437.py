"""Sorcerer movement and contact versus original NES $931c."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/sorcerer7437-native';d.mkdir(exist_ok=True)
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
  original=list((ROOT/'build/move7437/probe-7420-8fc0-94.cpu').read_bytes());cases=[]
  put('SPIRAM',off['LEVEL_ACTORS'],bytes(1024))
  for name in ('LEVEL_BASE_MAP','LEVEL_BASE_ATTR','LEVEL_BLOCKED','LEVEL_MAP','LEVEL_OCCUPANCY'):put('SPIRAM',off[name],bytes(3840))
  scenarios=[]
  for slot,phase,hp,(px,py),wall in itertools.product((10,94),(0,32,64,96),(1,131),((160,120),(200,200),(120,160)),(False,True)):
   scenarios.append((slot,phase,hp,px,py,wall,2,0))
  for hero,armor,hp in itertools.product(range(4),(0,32),(1,2,3,129,130,131)):
   scenarios.append((94,64,hp,168,168,False,hero,armor))
  for slot,phase,hp,px,py,wall,hero,armor in scenarios:
   mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x300:0x380]=[255 if wall else 0]*128;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
   mem[0x75]=mem[0x73]=slot;mem[0x400+slot]=22;mem[0x480+slot]=80;mem[0x500+slot]=80;mem[0x580+slot]=hp;mem[0x600+slot]=0;mem[0x100+10]=slot
   mem[0x480]=px//2;mem[0x500]=py//2;mem[0xa5]=0;mem[0xa6]=hero;mem[0xa7]=128;mem[0xac]=armor;mem[0xb2]=244;mem[0xb4]=1;mem[5]=phase;mem[0xc6]=16 if phase&32 else 0;mem[0x6e]=0
   put('SPIRAM',97088,bytes(mem[:2048]));call('NesCache',((24,1),))
   for name,value,size in [('player_count',1,1),('player_enabled',1,1),('player_health',500,2),('player_px',px,2),('player_py',py,2),('player_invulnerable',0,1),('player_class',hero,1),('player_upgrades',armor,1),('game_frame',phase,2)]:write(name,value,size)
   put('SPIRAM',off['LEVEL_ACTORS']+slot*8,struct.pack('<6BH',20,20,22,0,hp,1,0))
   put('SPIRAM',off['LEVEL_OBJECT_KIND']+slot,bytes([22]))
   cpu=MPU(memory=mem);cpu.pc=0x8fc0;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(100000):
    if cpu.pc==0x7fff:break
    cpu.step()
   else:raise AssertionError(hex(cpu.pc))
   call('NativeActor',((24,0),(22,slot)))
   actual=list(api.memory('SPIRAM',off['LEVEL_ACTORS']+slot*8,8));expected=[mem[0x480+slot]//4,mem[0x500+slot]//4,mem[0x580+slot],mem[0x600+slot]]
   case=(slot,phase,hp,px,py,wall,hero,armor)
   assert [actual[0],actual[1],actual[4],actual[6]]==expected,(case,actual,expected)
   assert read('player_health',2)==mem[0xb2]+256*mem[0xb4],('health',case,read('player_health',2),mem[0xb2]+256*mem[0xb4])
   call('NesCache',((24,0),));state=api.memory('SPIRAM',97088,2048)
   assert state[0x6e]==mem[0x6e],('queue',case,state[0x6e],mem[0x6e])
   assert state[0x100:0x120]==bytes(mem[0x100:0x120]) and state[0x380:0x400]==bytes(mem[0x380:0x400]),('links',case)
   cases.append(dict(input=case,after=expected,health=read('player_health',2)))
  generator_cases=[]
  for kind,phase,slow in itertools.product((40,41,42),(0,1,3,85,128,255),(0,16)):
   slot=40;mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x300:0x380]=[0]*128;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
   mem[0x75]=mem[0x73]=slot;mem[0x400+slot]=kind;mem[0x480+slot]=80;mem[0x500+slot]=80;mem[0x580+slot]=kind-39;mem[0x600+slot]=0;mem[0x100+10]=slot;mem[0x65]=100;mem[0x380+100]=101;mem[0xc7]=slow;mem[5]=phase;mem[0x6e]=0
   put('SPIRAM',97088,bytes(mem[:2048]));call('NesCache',((24,1),))
   put('SPIRAM',off['LEVEL_ACTORS'],bytes(1024));put('SPIRAM',off['LEVEL_ACTORS']+slot*8,struct.pack('<6BH',20,20,kind,0,kind-39,1,0));write('game_frame',phase,2)
   cpu=MPU(memory=mem);cpu.pc=0x9aab;cpu.y=slot;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(100000):
    if cpu.pc==0x7fff:break
    cpu.step()
   else:raise AssertionError(hex(cpu.pc))
   call('NativeActor',((24,1),(22,slot)));call('NesCache',((24,0),));state=api.memory('SPIRAM',97088,2048)
   assert state[0x600+slot]==mem[0x600+slot],('generator cooldown',kind,phase,slow,state[0x600+slot],mem[0x600+slot])
   actor=api.memory('SPIRAM',off['LEVEL_ACTORS']+100*8,8)
   if phase:
    assert [actor[0],actor[1],actor[2],actor[4],actor[6]]==[mem[0x480+100]//4,mem[0x500+100]//4,22,mem[0x580+100],16],('spawn',kind,phase,slow,list(actor))
   else:assert actor==bytes(8)
   assert state[0x65]==mem[0x65] and state[0x6e]==mem[0x6e],('allocation/queue',kind,phase,slow)
   generator_cases.append(dict(kind=kind,phase=phase,slow=slow))
  potion_cases=[]
  for hero,(kind,hp) in itertools.product(range(4),[(22,h) for h in (1,2,3,129,130,131)]+[(k,k-39) for k in (40,41,42)]):
   slot=40;mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
   mem[0x75]=mem[0x73]=slot;mem[0x400+slot]=kind;mem[0x480+slot]=80;mem[0x500+slot]=80;mem[0x580+slot]=hp;mem[0x600+slot]=0;mem[0x100+10]=slot;mem[0x65]=100
   put('SPIRAM',97088,bytes(mem[:2048]));call('NesCache',((24,1),));write('bomb_class',hero)
   put('SPIRAM',off['LEVEL_ACTORS']+slot*8,struct.pack('<6BH',20,20,kind,0,hp,1,0))
   effect=mem[0xbc28+(kind-18)*16+hero];strength=hp&127
   expected_kind=kind;expected_hp=hp
   if not effect or (effect>=128 and strength<=256-effect):expected_kind=0
   elif effect>=128:expected_hp-=256-effect
   elif effect!=kind:expected_kind=effect;expected_hp=(effect-28)%3+1
   call('NativeActor',((24,2),(22,slot)))
   actor=api.memory('SPIRAM',off['LEVEL_ACTORS']+slot*8,8)
   assert actor[2]==expected_kind and (not expected_kind or actor[4]==expected_hp),('potion',hero,kind,hp,effect,list(actor),expected_kind,expected_hp)
   potion_cases.append(dict(hero=hero,kind=kind,hp=hp,effect=effect))
  report=dict(passed=True,cases=cases,generator_cases=generator_cases,potion_cases=potion_cases,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),scope='ROM/native sorcerer movement, obstruction, invisibility phase, cooldowns, contact damage across all heroes/armour/strength, linked columns and queue admission.')
  (ROOT/'build/sorcerer7437-native.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'ROM/native sorcerer cases and',len(generator_cases),'generator cases and',len(potion_cases),'potion cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
