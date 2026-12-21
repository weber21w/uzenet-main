"""Deferred level-boundary passive health, results refill, and snapshot state."""
import hashlib,itertools,json,shutil,socket,subprocess,sys,time
import check_emulator
from check_emulator import Api,ROOT
FIRMWARE=ROOT/(sys.argv[1] if len(sys.argv)>1 else 'default')
check_emulator.OUT=FIRMWARE

def main():
 d=ROOT/'build/results19279/native';d.mkdir(parents=True,exist_ok=True)
 for pattern in ('GAUNT128.UZE','LVL000.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in FIRMWARE.glob(pattern):
   target=d/p.name
   if target.exists():target.unlink()
   if p.suffix=='.DAT':target.hardlink_to(p.resolve())
   else:shutil.copy2(p,target)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(ROOT/'default/cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None
 try:
  end=time.monotonic()+20
  while api is None:
   try:api=Api(port)
   except OSError:
    if time.monotonic()>end:raise
    time.sleep(.1)
  sym={v[2]:int(v[0],16) for line in (FIRMWARE/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('FireballsTick')
  sp=api.command('READ_REGS')['sp']
  def redirect(name,args=()):
   put('SRAM',sp+1,(sym[name]//2).to_bytes(2,'big'))
   for reg,value in args:api.command(f'WRITE_REG R{reg} {value}')
   api.command('STEP_INTO');run(name)
   api.command(f'WRITE_MEM IO 93 {sp&255} {sp>>8}')
  redirect('PlayerOtherClass',((24,1),))
  def call(name,args=()):redirect(name);redirect('PlayerOtherClass',args)
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  rom=list((ROOT/'build/results19279/reference/probe-19278-9835.cpu').read_bytes())
  def oracle(healths,clock):
   m=rom.copy();m[0xa5]=len(healths)-1;m[9]=clock;m[0x87]=0
   for i,h in enumerate(healths):
    m[0xa6+i]=3 if h else 131;m[0xaa+i]=0;m[0x0f+i]=0
    m[0xb2+i]=h&255;m[0xb4+i]=h>>8
   cpu=MPU(memory=m,pc=0x9835)
   for _ in range(1000):
    if cpu.pc in (0x988d,0x98a1):return [m[0xb2+i]+256*m[0xb4+i] for i in range(len(healths))],max(0,m[9]-1)
    cpu.step()
   raise AssertionError(hex(cpu.pc))
  snapshot_bytes=104+2*sym.get('gauntlet_passwords',1)
  cases=[]
  requests=list(itertools.product(range(4),(0,1),(0,1),(False,True),(1,2)))
  for hero,rank,clock,results,count in requests:
   put('SPIRAM',97088,bytes(2048));call('NesCache',((24,1),))
   write('player_count',count);write('player_transition',1);write('gauntlet_level_request',62)
   write('health_clock',clock);write('arrival_health_due',0);write('game_frame',7,2)
   for who in range(count):
    if who:call('PlayerSwap')
    write('player_class',hero);write('player_rank',rank);write('player_health',500+who,2)
    write('player_exit',1);write('player_teleport',0)
    if who:call('PlayerSwap')
   call('HealthTick',((24,1),))
   assert read('player_health',2)==500 and read('arrival_health_due')==int(clock==0)
   assert read('game_frame',2)==8
   # The pending drain is part of the join snapshot, not transient UI state.
   put('SPIRAM',120000+snapshot_bytes,bytes([165])*(160-snapshot_bytes));call('MonstersSave')
   write('arrival_health_due',0);call('MonstersLoad')
   assert read('arrival_health_due')==int(clock==0)
   assert api.memory('SPIRAM',120000+snapshot_bytes,160-snapshot_bytes)==bytes([165])*(160-snapshot_bytes)
   if results:call('PlayerResults',((24,0),))
   before=[]
   for who in range(count):
    if who:call('PlayerSwap')
    before.append(read('player_health',2))
    if who:call('PlayerSwap')
   expected,expected_clock=oracle(before,clock)
   call('MonstersInit')
   actual=[]
   for who in range(count):
    if who:call('PlayerSwap')
    actual.append(read('player_health',2))
    if who:call('PlayerSwap')
   assert actual==expected and read('health_clock')==expected_clock,(hero,rank,clock,results,count,before,actual,expected,read('health_clock'),expected_clock)
   assert read('arrival_health_due')==0
   cases.append(dict(hero=hero,rank=rank,clock=clock,results=results,players=count,before=before,after=actual))
  # Underflow and stale-state checks outside the results refill path.
  for health in (0,1):
   write('player_count',1);write('player_health',health,2);write('player_transition',1)
   write('arrival_health_due',1);call('MonstersInit');assert read('player_health',2)==0
  write('arrival_health_due',1);write('player_transition',0);write('player_class',3)
  call('MonstersInit');assert read('arrival_health_due')==0
  report=dict(passed=True,cases=len(cases),samples=cases,binary_sha256=hashlib.sha256((FIRMWARE/'GAUNT128.UZE').read_bytes()).hexdigest(),snapshot_bytes=snapshot_bytes,scope='ROM $9835 versus native deferred arrival: all heroes, two ranks, due/non-due clocks, ordinary/results exits, one/two players; snapshot roundtrip and guard; zero/one health and fresh-start reset.')
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='samples'}))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()

if __name__=='__main__':main()
