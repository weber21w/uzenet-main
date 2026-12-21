"""Key-door traversal compared with original ROM $9b6a."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/key-doors2344-avr';d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL*.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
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
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def step(mask=0):
   api.command(f'SET_INPUT 0 {mask} 20');api.command('STEP_INTO');run('gauntlet_update_begin');run('gauntlet_frame_ready')
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('MonstersTick')
  write('player_count',1);write('monster_work_limit',0)
  for name in ('LEVEL_BLOCKED','LEVEL_OCCUPANCY'):
   put('SPIRAM',off[name],bytes(3840))
  put('SPIRAM',11840,bytes(3840));put('SPIRAM',97088+0x100,bytes([128])*32)
  import sys,hashlib
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  rom=list((ROOT/'build/characters/right-game.cpu').read_bytes())
  def call(mem,pc,y=0):
   cpu=MPU(memory=mem);cpu.pc=pc;cpu.y=y;cpu.x=0;cpu.sp=253
   mem[0x1fe:0x200]=[254,127]
   for _ in range(20000):
    if cpu.pc==0x7fff:return
    cpu.step()
   raise AssertionError(hex(cpu.pc))
  layouts={
   'horizontal':[(8,8),(10,8),(12,8),(14,8),(16,8)],
   'vertical':[(8,8),(8,10),(8,12),(8,14),(8,16)],
   'corner':[(8,8),(10,8),(12,8),(12,10),(12,12)],
   'cross':[(10,10),(10,8),(12,10),(10,12),(8,10)],
   'ring':[(8,8),(10,8),(12,8),(12,10),(12,12),(10,12),(8,12),(8,10)],
   'horizontal_seam':[(60,8),(62,8),(0,8),(2,8),(4,8)],
   'single':[(8,8)]}
  layouts.update({name+"_terrain":coords for name,coords in list(layouts.items())})
  cases=[];activations=[]
  write('player_enabled',0);write('door_group',0)
  put('SPIRAM',120236,bytes(3))
  for name,coords in layouts.items():
   for contact in range(len(coords)):
    mem=rom.copy();mem[:2048]=bytes(2048);mem[0x100:0x120]=[128]*32
    mem[0x65]=100;mem[0x6b:0x6d]=[128,128];mem[0xae]=1
    for i,(x,y) in enumerate(coords):
     slot=10+i;mem[0x400+slot]=13+(i&1);mem[0x480+slot]=x*4;mem[0x500+slot]=y*4
     mem[0x380+slot]=mem[0x100+(x>>1)];mem[0x100+(x>>1)]=slot
    if name.endswith('_terrain'):
     x,y=coords[-1];mem[0x300+(y>>1)*4+(x>>4)]|=1<<((x>>1)&7)
    initial=bytes(mem[:2048]);call(mem,0x9b54,10+contact)
    put('SPIRAM',97088,initial);put('SPIRAM',15808,initial[0x400:0x480])
    x,y=coords[contact]
    for n,v,z in (('player_enabled',1,1),('player_px',x*8,2),('player_py',y*8,2),('player_x',x,1),('player_y',y,1),('player_health',1000,2),('player_keys',1,1),('player_attack',0,1),('player_transition',0,1)):
     write(n,v,z)
    api.command('WRITE_REG R24 0');api.command('WRITE_REG R25 0');run('PlayerTick')
    regs=api.command('READ_REGS');ret=int.from_bytes(api.memory('SRAM',regs['sp']+1,2),'big')
    api.command('STEP_INTO');api.command(f'RUN_TO {ret}');api.wait()
    cache=(sym['s240_cache']&4095)+520
    assert api.memory('SRAM',cache+11,2)==bytes(mem[0x6b:0x6d]),(name,contact,'activation ends')
    assert read('player_keys')==0 and api.memory('SPIRAM',15808,128)==bytes(mem[0x400:0x480]),(name,contact,'activation')
    activations.append(dict(layout=name,contact=contact,ends=mem[0x6b:0x6d]))
    api.command('STEP_INTO');run('MonstersTick');write('player_enabled',0)
    for frame in range(12):
     initial=bytes(mem[:2048]);head=mem[0x6e]
     call(mem,0x9b6a)
     put('SPIRAM',97088,initial);put('SPIRAM',15808,initial[0x400:0x480])
     api.command('WRITE_REG R24 0');api.command('WRITE_REG R25 0');run('OpenKeyDoors')
     regs=api.command('READ_REGS');ret=int.from_bytes(api.memory('SRAM',regs['sp']+1,2),'big')
     api.command('STEP_INTO');api.command(f'RUN_TO {ret}');api.wait()
     cache=(sym['s240_cache']&4095)+520
     actual=api.memory('SRAM',cache+0x6b-0x60,2)
     assert actual==bytes(mem[0x6b:0x6d]),(name,contact,frame,'ends',actual,mem[0x6b:0x6d])
     assert api.memory('SRAM',cache+0x65-0x60,1)[0]==mem[0x65],(name,contact,frame,'free')
     assert api.memory('SRAM',cache+0x6e-0x60,1)[0]==mem[0x6e],(name,contact,frame,'draws')
     assert api.memory('SPIRAM',15808,128)==bytes(mem[0x400:0x480]),(name,contact,frame,'kinds')
     assert api.memory('SPIRAM',97088+0x380,128)==bytes(mem[0x380:0x400]),(name,contact,frame,'links')
     cases.append(dict(layout=name,contact=contact,frame=frame,ends=list(actual),draws=(mem[0x6e]-head)&15))
     api.command('STEP_INTO');run('MonstersTick')
     if min(mem[0x6b:0x6d])>=128:break
    else:raise AssertionError((name,'queue did not finish'))
  report=dict(passed=True,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),activations=activations,cases=cases,
              scope='Compiled AVR two-ended door expansion versus original ROM: mixed door kinds, every contact point, corners, branches, ring convergence and horizontal wrap; ends, free list, draw queue, kinds and links.')
  (ROOT/'build/key-doors2344-avr.json').write_text(json.dumps(report,indent=2)+'\n')
  print('Passed',len(activations),'activations and',len(cases),'ROM/AVR key-door queue cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
