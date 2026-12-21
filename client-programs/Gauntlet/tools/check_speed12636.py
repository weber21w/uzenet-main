"""NES speed tables and native movement with existing/new speed equipment."""
import json,socket,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def check_replay(continuation):
 sample=next((c for c in continuation if c['update']==12636),None)
 return sample is not None and not sample['differences'] and sample['actual']['y']==139 and sample['actual']['upgrades']==54

def main():
 d=ROOT/'build/speed12636-native';d.mkdir(exist_ok=True)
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
  import hashlib,itertools,sys
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=list(next((ROOT/'build/key12631').glob('probe-12630-8c30-*.cpu')).read_bytes())
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  binary=(OUT/'Gauntlet.bin').read_bytes()
  oracle_cases=0
  for who,hero,equipment,direction in itertools.product(range(2),range(4),range(64),range(8)):
   mem=original.copy();mem[0xa6+who]=hero;mem[0xac+who]=equipment;mem[0x81]=direction
   cpu=MPU(memory=mem);cpu.x=who;cpu.pc=0x8b5a;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   while cpu.pc!=0x7fff:cpu.step()
   table='hero_diagonal' if direction&1 else 'hero_speed'
   assert binary[sym[table]+(hero|(equipment&4))]==cpu.a
   oracle_cases+=1
  cases=0
  for hero,mode,(dx,dy,buttons) in itertools.product(range(4),range(3),((-1,0,64),(1,0,128),(0,-1,16),(0,1,32),(-1,-1,80),(1,-1,144),(-1,1,96),(1,1,160))):
   # mode0: ordinary; mode1: already equipped; mode2: collect this tick.
   mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x300:0x380]=[0]*128;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
   mem[0x480]=128;mem[0x500]=64;mem[0x400]=2
   mem[0x110]=0
   if mode==2:
    mem[0x380]=21;mem[0x415]=66;mem[0x495]=128;mem[0x515]=64
   put('SPIRAM',97088,bytes(mem[:2048]));put('SPIRAM',15808,bytes(mem[0x400:0x480]));call('NesCache',((24,1),))
   for base in (88384,11840,92224):put('SPIRAM',base,bytes(3840))
   for name,value,size in (
    ('player_px',256,2),('player_py',128,2),('player_x',32,1),('player_y',16,1),
    ('player_class',hero,1),('player_upgrades',4 if mode==1 else 0,1),('player_health',500,2),('player_count',1,1),
    ('player_attack',0,1),('player_teleport',0,1),('player_transition',0,1),('player_exit',0,1),('player_notice',0,1),
    ('player_dirty',0,1),('player_invulnerable',0,1),('interaction_work',0,1),('player_moves',0,2)):
    write(name,value,size)
   call('PlayerTick',((24,buttons),(25,0),(22,0)))
   speed=binary[sym['hero_diagonal' if dx and dy else 'hero_speed']+(hero|(4 if mode else 0))]
   assert (read('player_px',2),read('player_py',2))==(256+dx*speed,128+dy*speed),(hero,mode,dx,dy,read('player_px',2),read('player_py',2),speed)
   assert read('player_upgrades')==(4 if mode else 0)
   if mode==2:assert api.memory('SPIRAM',15808+21,1)==bytes([0])
   cases+=1
  guide_cases=0
  for hero,equipment,dx,dy in itertools.product(range(4),(0,4),(-1,1),(-1,1)):
   mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
   put('SPIRAM',97088,bytes(mem[:2048]));call('NesCache',((24,1),))
   for base in (88384,11840,92224):put('SPIRAM',base,bytes(3840))
   for name,value,size in (('player_px',256,2),('player_py',128,2),('player_class',hero,1),('player_upgrades',equipment,1)):
    write(name,value,size)
   # Caller has already established a blocked cardinal route. Check the
   # helper's first clear diagonal for horizontal and vertical approaches.
   gx,gy=(dx,0) if dy<0 else (0,dx)
   call('PlayerGuide',((24,gx&255),(22,gy&255)))
   speed=binary[sym['hero_diagonal']+(hero|equipment)]
   ex,ey=(dx,-1) if dy<0 else (-1,dx)
   assert (read('player_px',2),read('player_py',2))==(256+ex*speed,128+ey*speed),(hero,equipment,gx,gy,'guide')
   guide_cases+=1
  # Boosted elf diagonal has three pixels available, but a wall permits two.
  partial_cases=0
  for dx,dy,buttons in ((1,1,160),(1,-1,144),(-1,1,96),(-1,-1,80)):
   mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
   put('SPIRAM',97088,bytes(mem[:2048]));call('NesCache',((24,1),))
   for base in (88384,11840,92224):put('SPIRAM',base,bytes(3840))
   px=254 if dx>0 else 258
   for row in range(14,21):put('SPIRAM',88384+row*64+(34 if dx>0 else 31),bytes([1]))
   for name,value,size in (('player_px',px,2),('player_py',128,2),('player_class',3,1),('player_upgrades',4,1),('player_attack',0,1),('interaction_work',0,1),('player_dirty',0,1)):
    write(name,value,size)
   call('PlayerTick',((24,buttons),(25,0),(22,0)))
   assert (read('player_px',2),read('player_py',2))==(px+dx*2,128+dy*2),(dx,dy,'partial diagonal',read('player_px',2),read('player_py',2))
   partial_cases+=1
  report=dict(passed=True,rom_speed_cases=oracle_cases,native_movement_cases=cases,partial_diagonal_cases=partial_cases,guide_cases=guide_cases,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
  (ROOT/'build/speed12636-native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
