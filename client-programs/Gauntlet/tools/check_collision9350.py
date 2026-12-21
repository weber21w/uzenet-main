"""Diagonal terrain-component priority versus original NES $872b."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/collision9350-native';d.mkdir(exist_ok=True)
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
  original=list((ROOT/'build/move7512/probe-7511-8b47-0.cpu').read_bytes());cases=[]
  configurations=[] if '--snapshot-only' in sys.argv else itertools.product((3,19,28),(-1,1),(-1,1),(False,True),(False,True),(0,1,7,8))
  for kind,dx,dy,swap,wall,offset in configurations:
   px,py=168,160
   ax,ay=(px+dx*offset,py+dy*16) if swap else (px+dx*16,py+dy*offset)
   # Native actors have 8px anchors; shift the player for fractional offsets.
   px-=ax%8;py-=ay%8;ax-=ax%8;ay-=ay%8
   tx,ty=px+dx,py+dy;slot=10
   mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x300:0x380]=[0]*128;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
   mem[0x480]=px//2;mem[0x500]=py//2;mem[0x21]=(py&1)*128;mem[0x23]=(px&1)*128;mem[0x81]={(1,1):1,(1,-1):3,(-1,-1):5,(-1,1):7}[dx,dy]
   mem[0x400+slot]=kind;mem[0x480+slot]=ax//2;mem[0x500+slot]=ay//2;mem[0x100+ax//16]=slot
   if wall:
    # A complete wall in the other axis; actor and terrain can win different components.
    for n in range(3):
     wx,wy=((px//16+dx)*16,(py//16+n-1)*16) if swap else ((px//16+n-1)*16,(py//16+dy)*16)
     mem[0x300+(wy//16)*4+wx//128]|=1<<((wx//16)&7)
   put('SPIRAM',97088,bytes(mem[:2048]));call('NesCache',((24,1),))
   cpu=MPU(memory=mem);cpu.pc=0x872b;cpu.x=0;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(100000):
    if cpu.pc==0x7fff:break
    cpu.step()
   else:raise AssertionError(hex(cpu.pc))
   expected=0 if mem[0x82] else (256|slot+1) if mem[0x74]==slot else 1
   for name in ('LEVEL_BLOCKED','LEVEL_OCCUPANCY','LEVEL_INTERACTION'):put('SPIRAM',off[name],bytes(3840))
   if wall:
    for n in range(3):
     wx,wy=((px//16+dx)*16,(py//16+n-1)*16) if swap else ((px//16+n-1)*16,(py//16+dy)*16)
     for yy in range(2):put('SPIRAM',off['LEVEL_BLOCKED']+(wy//8+yy)*64+wx//8,bytes([1,1]))
   put('SPIRAM',off['LEVEL_ACTORS']+slot*8,struct.pack('<6BH',ax//8,ay//8,kind,0,1,1,0))
   write('player_px',px,2);write('player_py',py,2)
   call('PlayerObstruction',((24,tx&255),(25,tx>>8),(22,ty&255),(23,ty>>8)))
   regs=api.command('READ_REGS');actual=regs['regs'][24]|regs['regs'][25]<<8
   case=(kind,dx,dy,swap,wall,offset);assert actual==expected,(case,actual,expected,mem[0x82],mem[0x74])
   cases.append(dict(input=case,hit=actual))
  snapshot=ROOT/'build/collision9350/debug-before.spi'
  captured=None
  if '--snapshot-only' in sys.argv:assert snapshot.exists(), 'Capture the state before update9350 first'
  if snapshot.exists():
   image=snapshot.read_bytes()
   for base,size in ((97088,2048),(96064,1024),(off['LEVEL_BLOCKED'],3840),(off['LEVEL_INTERACTION'],3840)):
    put('SPIRAM',base,image[base:base+size])
   call('NesCache',((24,1),))
   write('player_px',344,2);write('player_py',16,2)
   call('PlayerObstruction',((24,345&255),(25,345>>8),(22,15),(23,0)))
   regs=api.command('READ_REGS');actual=regs['regs'][24]|regs['regs'][25]<<8
   mem=original.copy();mem[:2048]=(ROOT/'build/tas/reference.ram').read_bytes()[9349*2048:9350*2048]
   mem[0x81]=3;cpu=MPU(memory=mem);cpu.pc=0x872b;cpu.x=0;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(100000):
    if cpu.pc==0x7fff:break
    cpu.step()
   else:raise AssertionError(hex(cpu.pc))
   assert actual==1 and mem[0x82]==0 and mem[0x74]==128,('captured9350',actual,mem[0x82],mem[0x74])
   # Exercise the caller too: neither blocked cardinal fallback may arm a
   # push. Otherwise the following down input is consumed by melee recovery.
   for name,value,size in (
    ('player_px',344,2),('player_py',16,2),('player_x',43,1),('player_y',2,1),
    ('player_class',3,1),('player_health',383,2),('player_count',1,1),
    ('player_direction',3,1),('player_attack',0,1),('player_teleport',0,1),
    ('player_transition',0,1),('player_exit',0,1),('player_notice',0,1),
    ('player_dirty',0,1),('player_invulnerable',0,1),('interaction_work',0,1)):
    write(name,value,size)
   call('PlayerTick',((24,144),(25,0),(22,0)))
   assert (read('player_px',2),read('player_py',2),read('player_attack'))==(344,16,0)
   assert list(api.memory('SPIRAM',96064+10*8,8))[4:7:2]==[8,255], 'Blocked fallback armed the push block'
   call('PlayerTick',((24,32),(25,0),(22,0)))
   assert (read('player_px',2),read('player_py',2))==(344,19), 'Spurious melee recovery consumed update9351'
   captured=dict(update=9350,player=[344,16],native_obstruction=actual,nes_target=mem[0x74],snapshot_sha256=hashlib.sha256(image).hexdigest())
  report=dict(passed=True,cases=cases,captured=captured,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),scope='ROM $872b versus AVR PlayerObstruction: mirrored diagonal terrain/actor component ties, both axes, push blocks, enemies and generators; clear and wall controls.')
  (ROOT/'build/collision9350-native.json').write_text(json.dumps(report,indent=2)+'\n')
  print('Passed',len(cases),'ROM collision priority cases; captured9350:',captured is not None)
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()



