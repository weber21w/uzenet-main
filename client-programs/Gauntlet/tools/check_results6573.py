"""Results count-up versus original NES $86d0-$86fc."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/results6573-native';d.mkdir(exist_ok=True)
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
  rom=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()
  original[0x8000:0xa000]=rom[16+3*8192:16+4*8192]
  def oracle(hero,rank,health,escaped):
   mem=original.copy();mem[0x18b]=rank*8+hero*2
   mem[0xb2]=health&255;mem[0xb4]=health>>8;mem[0xa6]=0x40 if escaped else 0;mem[0xc4]=0
   mem[0xc248]=0x60 # Stub only the sound dispatch, preserving results arithmetic.
   cpu=MPU(memory=mem);cpu.pc=0x86d0;cpu.x=0
   for _ in range(100):
    if cpu.pc==0x86fe:return mem[0xb2]+256*mem[0xb4],not bool(mem[0xc4]&1)
    cpu.step()
   raise AssertionError(hex(cpu.pc))
  def setup(hero,rank,health,escaped):
   write('player_class',hero);write('player_rank',rank);write('player_health',health,2);write('player_exit',escaped)
  for count in (1,2):
   write('player_count',count)
   for hero in range(4):
    for rank in range(9):
     limit=original[0xc83e+rank*8+hero*2]+256*original[0xc83f+rank*8+hero*2]
     for health in (0,255,limit-1,limit,limit+255,limit+256,9999,65535):
      for escaped in (0,1):
       setup(hero,rank,health,escaped)
       call('PlayerSwap');setup((hero+1)%4,8-rank,1000,1);call('PlayerSwap')
       expected,waiting=oracle(hero,rank,health,escaped)
       other,other_wait=oracle((hero+1)%4,8-rank,1000,1) if count==2 else (1000,False)
       call('PlayerResults',((24,3),));pending=api.command('READ_REGS')['regs'][24]
       assert read('player_health',2)==expected,(count,hero,rank,health,escaped,expected)
       assert pending==int(waiting)+2*int(other_wait),(count,hero,rank,health,escaped,pending)
       assert (read('player_class'),read('player_rank'),read('player_exit'))==(hero,rank,escaped)
       call('PlayerSwap');assert read('player_health',2)==other;call('PlayerSwap')
       # A completed player's bit stays clear while the other player counts.
       if count==2 and pending in (1,2):
        before=(expected,other)
        call('PlayerResults',((24,pending),))
        actual=[read('player_health',2)];call('PlayerSwap');actual.append(read('player_health',2));call('PlayerSwap')
        done=1 if pending==1 else 0
        assert actual[done]==before[done],(pending,before,actual)
       cases.append(dict(players=count,hero=hero,rank=rank,health=health,escaped=escaped,after=expected,pending=pending))
  report=dict(passed=True,cases=cases,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),scope='Original results instructions versus AVR: all heroes/ranks, one and two players, escaped/not escaped, cap boundary, cap+255/+256, debug health and 16-bit overflow; completion latch preserved.')
  (ROOT/'build/results6573-native.json').write_text(json.dumps(report,indent=2)+'\n')
  print('Passed',len(cases),'original/native count-up cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
