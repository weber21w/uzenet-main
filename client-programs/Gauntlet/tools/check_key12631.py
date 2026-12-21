"""Chest opening versus original NES object initialization and list updates."""
import json,socket,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def check_replay(continuation):
 sample=next((c for c in continuation if c['update']==12631),None)
 return sample is not None and not sample['differences'] and sample['actual']['keys']==0

def main():
 chest_cells=0
 for level in range(101):
  pack=(OUT/f'LVL{level:03d}.DAT').read_bytes()
  if pack[508:511]==b'GEX':
   size=(len(pack)-512)//pack[511];start=512+pack[507]*size
   pack=pack[start:start+size]
  assert pack[:4]==b'GAU1'
  source=(ROOT/f'build/levels/{level:03d}.cpu').read_bytes()
  for slot in range(2,128):
   if source[0x400+slot]!=47:continue
   x,y=source[0x480+slot]//4,source[0x500+slot]//4
   for dy in range(2):
    for dx in range(2):
     assert pack[11840+(y+dy)*64+x+dx]==slot+1,(level,slot,'missing chest interaction')
     chest_cells+=1
 d=ROOT/'build/key12631-native';d.mkdir(exist_ok=True)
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
  contents={0}
  for p in (ROOT/'build/levels').glob('*.cpu'):
   data=p.read_bytes();contents.update(data[0x580+i] for i in range(128) if data[0x400+i]==47)
  cases=0;slot=21;x=32;y=16
  for kind,keys,used in itertools.product(sorted(contents),(0,1,2),(False,True)):
   mem=original.copy();mem[0x415]=47;mem[0x595]=kind;mem[0xae]=keys;mem[0x76]=0
   if used:mem[0x66:0x69]=[128]*3
   put('SPIRAM',97088,bytes(mem[:2048]));put('SPIRAM',15808,bytes(mem[0x400:0x480]));put('SPIRAM',15936,bytes(mem[0x580:0x600]));call('NesCache',((24,1),))
   put('SPIRAM',96064+slot*8,bytes(8))
   for row in range(2):
    put('SPIRAM',88384+(y+row)*64+x,bytes([1,1]));put('SPIRAM',11840+(y+row)*64+x,bytes([slot+1]*2))
   for name,value,size in (('player_keys',keys,1),('player_attack',0,1),('player_firing',0,1),('interaction_work',0,1),('monster_active',0,1),('monster_peak',0,1)):
    write(name,value,size)
   cpu=MPU(memory=mem);cpu.x=0;cpu.y=slot;cpu.pc=0x8c9b;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(100000):
    if cpu.pc==0x7fff:break
    cpu.step()
   else:raise AssertionError(hex(cpu.pc))
   call('BumpObject',((24,slot+1),));call('NesCache',((24,0),))
   state=api.memory('SPIRAM',97088,2048);actual_kind=api.memory('SPIRAM',15808+slot,1)[0]
   case=(kind,keys,used)
   assert read('player_keys')==mem[0xae],(case,'keys')
   assert actual_kind==mem[0x415]==state[0x415],(case,'kind',actual_kind,mem[0x415])
   if keys and actual_kind:
    assert api.memory('SPIRAM',15936+slot,1)[0]==mem[0x595],(case,'state')
    assert state[0x595]==mem[0x595],(case,'raw state')
   for begin,end in ((0x65,0x69),(0x100,0x120),(0x380,0x400)):
    assert state[begin:end]==bytes(mem[begin:end]),(case,'lists',hex(begin))
   assert state[0x6e]==mem[0x6e],(case,'queue',state[0x6e],mem[0x6e])
   live=actual_kind in (3,18,19,20,22,24,25) or 28<=actual_kind<=36 or 40<=actual_kind<=42
   floor=10<=actual_kind<=12 or 54<=actual_kind<=59 or actual_kind in (62,63)
   blocked=bool(actual_kind) and not live and not floor
   for row in range(2):
    assert api.memory('SPIRAM',88384+(y+row)*64+x,2)==bytes([blocked]*2),(case,'blocking')
    expected_object=0 if live or not actual_kind else slot+1
    assert api.memory('SPIRAM',11840+(y+row)*64+x,2)==bytes([expected_object]*2),(case,'interaction')
   if live:
    actor=api.memory('SPIRAM',96064+slot*8,8)
    assert list(actor[:3])==[x,y,actual_kind] and actor[4]==mem[0x595],(case,'actor initialization')
    for row in range(2):
     assert api.memory('SPIRAM',92224+(y+row)*64+x,2)==bytes([slot+1]*2),(case,'occupancy')
   cases+=1
  for dx,dy in itertools.product((-1,0,1),repeat=2):
   if not (dx or dy):continue
   mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x300:0x380]=[0]*128;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
   mem[0x110]=slot;mem[0x415]=47;mem[0x495]=128;mem[0x515]=64
   put('SPIRAM',97088,bytes(mem[:2048]));call('NesCache',((24,1),))
   gap=12 if dx and dy else 16
   px,py=256-dx*gap,128-dy*gap
   write('player_px',px,2);write('player_py',py,2)
   if dx and dy:
    call('DiagonalTarget',((24,dx&255),(22,dy&255)))
    regs=api.command('READ_REGS')['regs']
    assert regs[24]+256*regs[25]==512|slot+1,(dx,dy,'chest misrouted to monster damage')
   put('SPIRAM',88384,bytes(3840));put('SPIRAM',11840,bytes(3840))
   for row in range(2):
    put('SPIRAM',88384+(16+row)*64+32,bytes([1,1]))
    put('SPIRAM',11840+(16+row)*64+32,bytes([slot+1]*2))
   put('SPIRAM',15808+slot,bytes([47]));put('SPIRAM',15936+slot,bytes([66]))
   for name,value in (('player_keys',1),('player_attack',0),('player_firing',0),('interaction_work',0)):write(name,value)
   call('PlayerBumpAt',((24,(px+dx)&255),(25,(px+dx)>>8),(22,(py+dy)&255),(23,(py+dy)>>8)))
   assert read('player_keys')==0 and api.memory('SPIRAM',15808+slot,1)==bytes([66]),(dx,dy,'movement did not open chest')
  report=dict(passed=True,cases=cases,movement_directions=8,chest_cells=chest_cells,contents=sorted(contents),binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),scope='Exported chest interactions; all captured chest contents, empty chests, zero/one/two keys, active/exhausted pressure-plate chains; NES initialization, keys, queue, lists, collision and native actors.')
  (ROOT/'build/key12631-native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
