"""Equipment pickup state, removal and shared cleanup versus NES $82c6."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/equipment6441-native';d.mkdir(exist_ok=True)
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
  import sys,hashlib
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=list((ROOT/'build/equipment6441/probe-82c6.cpu').read_bytes());cases=[]
  slot=100
  def setup(kind):
   ram=bytearray(2048);ram[0x100:0x120]=bytes([128])*32;ram[0x380:0x400]=bytes([128])*128
   ram[0x65]=128;ram[0x104]=slot;ram[0x400+slot]=kind;ram[0x480+slot]=32;ram[0x500+slot]=32
   put('SPIRAM',off['LEVEL_NES_RAM'],ram);call('NesCache',((24,1),))
   put('SPIRAM',off['LEVEL_OBJECT_KIND']+slot,bytes([kind]));write('interaction_work',0)
   for y in (8,9):put('SPIRAM',11840+y*64+8,bytes([slot+1])*2)
  def oracle(kind,prior,who):
   mem=original.copy();mem[0xac+who]=prior
   cpu=MPU(memory=mem);cpu.pc=0x82c6;cpu.a=kind;cpu.x=who;cpu.y=slot
   for _ in range(40):
    if cpu.pc==0x82da:return mem[0xac+who]
    cpu.step()
   raise AssertionError('NES equipment dispatch failed')
  def collected():
   assert api.memory('SPIRAM',off['LEVEL_OBJECT_KIND']+slot,1)==b'\0'
   assert api.memory('SPIRAM',off['LEVEL_NES_RAM']+0x400+slot,1)==b'\0'
   for y in (8,9):assert api.memory('SPIRAM',11840+y*64+8,2)==b'\0\0'
   assert read('interaction_work')==1
  for who in (0,1):
   if who:call('PlayerSwap')
   for hero in range(4):
    write('player_class',hero)
    for kind in (0x41,0x44):
     for prior in (0,2,16,18,63):
      setup(kind);write('player_upgrades',prior)
      expected=oracle(kind,prior,who);call('Touch',((24,slot+1),))
      assert read('player_upgrades')==expected,(who,hero,kind,prior,expected)
      collected();assert read('game_sfx')==0x11
      cases.append(dict(player=who,hero=hero,kind=kind,before=prior,after=expected))
   if who:call('PlayerSwap')
  # Shared consumption must retain limits and the effects of the other pickups.
  for kind in (1,0x35,0x33,0x34,0x31,0x32):
   setup(kind);write('player_keys',3);write('player_bombs',3);write('player_attack',0);write('player_health',100,2)
   put('SPIRAM',off['LEVEL_OBJECT_STATE']+slot,b'\x64');call('Touch',((24,slot+1),));collected()
   if kind==1:assert read('player_attack')==248
   elif kind==0x35:assert read('player_keys')==4
   elif kind in (0x33,0x34):assert read('player_bombs')==4
   else:assert read('player_health',2)==200
  for kind,field in ((0x35,'player_keys'),(0x33,'player_bombs'),(0x34,'player_bombs')):
   setup(kind);write(field,10);call('Touch',((24,slot+1),))
   assert read(field)==10 and read('interaction_work')==0
   assert api.memory('SPIRAM',off['LEVEL_OBJECT_KIND']+slot,1)==bytes([kind])
  # A pending interaction prevents another pickup in this update.
  setup(0x44);write('player_upgrades',2);write('interaction_work',1);call('Touch',((24,slot+1),))
  assert read('player_upgrades')==2 and api.memory('SPIRAM',off['LEVEL_OBJECT_KIND']+slot,1)==b'\x44'
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),equipment_cases=cases,shared_cleanup_cases=10,scope='80 native/NES pickup-bit cases: both player slots, four classes, repeat pickups and unrelated bits; object removal and equipment cue; shared pickup effects, capacity limits and pending interaction.')
  (ROOT/'build/equipment6441-native.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'equipment cases and 10 cleanup/guard cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
