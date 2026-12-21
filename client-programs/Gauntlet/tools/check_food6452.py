"""Food caps and treasure ranks versus NES $8f36/$c7d8."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/food6452-native';d.mkdir(exist_ok=True)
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
  original=list((ROOT/'build/food6452/probe-8f36.cpu').read_bytes());cases=[];rank_cases=[]
  slot=100
  def setup(kind,amount):
   ram=bytearray(2048);ram[0x100:0x120]=bytes([128])*32;ram[0x380:0x400]=bytes([128])*128
   ram[0x65]=128;ram[0x104]=slot;ram[0x400+slot]=kind;ram[0x480+slot]=32;ram[0x500+slot]=32
   put('SPIRAM',off['LEVEL_NES_RAM'],ram);call('NesCache',((24,1),))
   put('SPIRAM',off['LEVEL_OBJECT_KIND']+slot,bytes([kind]));write('interaction_work',0)
   put('SPIRAM',off['LEVEL_OBJECT_STATE']+slot,bytes([amount]))
  def rank_oracle(hero,treasure,who):
   mem=original.copy();mem[0xa6+who]=hero;mem[0xb6+who]=treasure&255;mem[0xb8+who]=treasure>>8
   cpu=MPU(memory=mem);cpu.pc=0xc7d8;cpu.x=who;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(200):
    if cpu.pc==0x7fff:
     index=mem[0x18b+who];return index>>3,mem[0xc83e+index]+256*mem[0xc83f+index]
    cpu.step()
   raise AssertionError('NES rank routine did not return')
  def food_oracle(hero,rank,health,amount,who):
   mem=original.copy();mem[0x18b+who]=rank*8+hero*2;mem[0xb2+who]=health&255;mem[0xb4+who]=health>>8
   cpu=MPU(memory=mem);cpu.pc=0x8f36;cpu.x=who;cpu.y=slot;cpu.a=amount
   for _ in range(80):
    if cpu.pc==0x8f5a:return mem[0xb2+who]+256*mem[0xb4+who]
    cpu.step()
   raise AssertionError('NES food routine did not reach sound dispatch')
  thresholds=[int.from_bytes(bytes(original[0xc82c+i*2:0xc82e+i*2]),'little') for i in range(8)]
  treasures=sorted({0,9999,*[x+d for x in thresholds for d in (-1,0,1)]})
  for who in (0,1):
   if who:call('PlayerSwap')
   for hero in range(4):
    write('player_class',hero);write('player_rank',0)
    for treasure in treasures:
     expected_rank,limit=rank_oracle(hero,treasure,who)
     write('player_treasure',treasure,2);call('RankUp');assert read('player_rank')==expected_rank
     call('HealthLimit');regs=api.command('READ_REGS')['regs'];actual=regs[24]+256*regs[25]
     assert actual==limit,(who,hero,treasure,expected_rank,actual,limit)
     rank_cases.append(dict(player=who,hero=hero,treasure=treasure,rank=expected_rank,maximum=limit))
    for rank in range(9):
     write('player_rank',rank)
     limit=original[0xc83e+rank*8+hero*2]+256*original[0xc83f+rank*8+hero*2]
     probes=[(limit-101,100),(limit-1,100),(limit,100),(9999,100)]
     if rank==4:probes += [(0,0),(limit-1,1),(limit-150,200),(limit-1,255)]
     for kind in (0x31,0x32):
      for health,amount in probes:
       setup(kind,amount);write('player_health',health,2);call('Touch',((24,slot+1),))
       expected=food_oracle(hero,rank,health,amount,who);actual=read('player_health',2)
       assert actual==expected,(who,hero,rank,kind,health,amount,expected,actual)
       assert read('player_rank')==rank and read('interaction_work')==1
       assert api.memory('SPIRAM',off['LEVEL_OBJECT_KIND']+slot,1)==b'\0'
       cases.append(dict(player=who,hero=hero,rank=rank,food=kind,before=health,amount=amount,after=actual,maximum=limit))
   if who:call('PlayerSwap')
  # Different simultaneous ranks stay attached to their own player on swaps.
  write('player_class',0);write('player_rank',2);call('HealthLimit');regs=api.command('READ_REGS')['regs'];first=regs[24]+256*regs[25]
  call('PlayerSwap');write('player_class',3);write('player_rank',6);call('HealthLimit');regs=api.command('READ_REGS')['regs'];second=regs[24]+256*regs[25]
  call('PlayerSwap');assert read('player_class')==0 and read('player_rank')==2
  assert (first,second)==(1140,1540)
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),rank_cases=rank_cases,food_cases=cases,independent_player_caps=True,scope='Original NES instruction execution versus native AVR: four heroes, all nine ranks, each treasure threshold below/at/above, both player slots and both food kinds; below/at/over cap including9999 preset, byte-carry/zero food values and independent player ranks.')
  (ROOT/'build/food6452-native.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(rank_cases),'rank/cap cases and',len(cases),'food cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
