"""Native stronger-shot pickup, lifecycle and deferred brick damage."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/equipment-lifecycle-native';d.mkdir(exist_ok=True)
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
  def fixture(kind,state=3,slot=90):
   write('interaction_work',0);write('exit_next',0)
   put('SPIRAM',15808+slot,bytes([kind]));put('SPIRAM',15936+slot,bytes([state]))
   put('SPIRAM',97088+0x400+slot,bytes([kind]))
   put('SPIRAM',97088+0x480+slot,bytes([80]));put('SPIRAM',97088+0x500+slot,bytes([80]))
   put('SRAM',cache+1280+slot-64,bytes([80]))
   put('SRAM',cache+256+slot-64,bytes([128]))
   put('SRAM',cache+768+10,bytes([slot]))
   for y in (20,21):
    put('SPIRAM',11840+y*64+20,bytes([slot+1])*2)
    put('SPIRAM',88384+y*64+20,bytes([1])*2)
  import sys,hashlib
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=list((ROOT/'build/upgrade5175/writer-82da.cpu').read_bytes());cases=[]
  for side in (0,1):
   for flags in (0,2,63):
    if side:call('PlayerSwap')
    write('player_upgrades',flags);fixture(65)
    mem=original.copy();mem[0xac+side]=flags
    cpu=MPU(memory=mem);cpu.pc=0x82c6;cpu.a=65;cpu.x=side;cpu.y=90
    for _ in range(100):
     if cpu.pc==0x82da:break
     cpu.step()
    else:raise AssertionError('ROM pickup did not reach sound call')
    call('Touch',((24,91),))
    assert read('player_upgrades')==mem[0xac+side],(side,flags)
    assert read('game_sfx')==17
    assert api.memory('SPIRAM',15808+90,1)==bytes(1)
    assert api.memory('SPIRAM',97088+0x400+90,1)==bytes(1)
    for y in (20,21):
     assert api.memory('SPIRAM',11840+y*64+20,2)==bytes(2)
     assert api.memory('SPIRAM',88384+y*64+20,2)==bytes(2)
    cases.append(dict(side=side,before=flags,after=read('player_upgrades')))
    if side:call('PlayerSwap')
  write('player_upgrades',0);call('PlayerSwap');write('player_upgrades',2);call('PlayerSwap')
  write('player_count',2);write('player_transition',1);call('MonstersInit')
  assert read('player_upgrades')==0
  call('PlayerSwap');assert read('player_upgrades')==2;call('PlayerSwap')
  # State serialization must not overwrite shots, passwords or sack flags.
  canary=bytes(range(64));put('SPIRAM',120160,canary)
  call('MonstersSave');write('player_upgrades',63);call('PlayerSwap');write('player_upgrades',0);call('PlayerSwap');call('MonstersLoad')
  assert read('player_upgrades')==0
  call('PlayerSwap');assert read('player_upgrades')==2;call('PlayerSwap')
  assert api.memory('SPIRAM',120160,64)==canary
  # A dead partner leaves equipment with the sack; collection ORs flags.
  write('player_upgrades',2);write('player_health',0,2);write('player_px',160,2);write('player_py',160,2)
  write('dead_players',0);write('interaction_work',0);put('SPIRAM',15808,bytes(2))
  call('PlayerTick',((24,0),(25,0),(22,0)))
  assert api.memory('SPIRAM',120212,1)==bytes([2])
  assert api.memory('SPIRAM',15808,1)==bytes([74])
  call('PlayerSwap');write('player_upgrades',0);write('interaction_work',0)
  call('Touch',((24,1),));assert read('player_upgrades')==2
  assert api.memory('SPIRAM',15808,1)==bytes(1)
  call('PlayerSwap')
  write('player_transition',0);call('MonstersInit')
  assert read('player_upgrades')==0
  call('PlayerSwap');assert read('player_upgrades')==0;call('PlayerSwap')
  # Original $80b2 reduces brick HP by the owner's damage. Final destruction
  # remains deferred until the next player-update boundary in the native port.
  bricks=[]
  for hero in range(4):
   for flags in (0,2):
    for hp in (1,3,6):
     mem=original.copy();mem[0x8c]=8;mem[0xac]=flags;mem[0xa6]=hero;mem[0x45a]=5;mem[0x5da]=hp
     cpu=MPU(memory=mem);cpu.pc=0x80b2;cpu.y=90
     for _ in range(100):
      if cpu.pc in (0x80de,0x80f7):break
      cpu.step()
     else:raise AssertionError('ROM brick damage did not finish')
     remaining=cpu.a if cpu.pc==0x80de else 0
     amount=(-mem[0x9fa6+hero+((flags&2)<<1)])&255
     fixture(5,hp);call('Reveal',((24,91),(22,amount)))
     if remaining:
      assert api.memory('SPIRAM',15936+90,1)==bytes([remaining])
      assert read('exit_next')==0
     else:
      assert read('exit_next')==91 and api.memory('SPIRAM',15808+90,1)==bytes([5])
      call('Reveal',((24,91),(22,255)))
      assert api.memory('SPIRAM',15808+90,1)==bytes(1)
     bricks.append(dict(hero=hero,flags=flags,hp=hp,remaining=remaining))
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),pickups=cases,bricks=bricks,transition_persistence=True,new_game_reset=True,swap=True,save_load=True,snapshot_canaries=True,sack_inheritance=True,scope='AVR pickup/consumption versus ROM $82c6; two-player swap, room/new-game lifecycle, snapshot bounds, death sack inheritance and deferred brick strength versus ROM $80b2. Full UART pair not exercised.')
  (ROOT/'build/equipment-lifecycle.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed equipment lifecycle and',len(bricks),'brick cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
