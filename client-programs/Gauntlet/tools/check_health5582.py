"""Passive health drain during teleport phases versus NES $9835."""
import json,socket,struct,subprocess,time,shutil,sys
import check_emulator
from check_emulator import Api,ROOT
OUT=ROOT/(sys.argv[1] if len(sys.argv)>1 else 'default')
check_emulator.OUT=OUT

def main():
 d=ROOT/'build/health5582-native';d.mkdir(exist_ok=True)
 for pattern in ('GAUNT128.UZE','LVL000.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(ROOT/'default/cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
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
  original=list((ROOT/'build/move5576/probe-82c6.cpu').read_bytes());cases=[]
  def oracle(states,healths,clock):
   mem=original.copy();mem[0xa5]=len(states)-1;mem[9]=clock;mem[0x87]=0
   for who,(state,health) in enumerate(zip(states,healths)):
    mem[0xa6+who]=0;mem[0xaa+who]=0;mem[0x0f+who]=state
    mem[0xb2+who]=health&255;mem[0xb4+who]=health>>8
   cpu=MPU(memory=mem);cpu.pc=0x9835
   for _ in range(500):
    if cpu.pc in (0x988d,0x98a1):
     return [mem[0xb2+i]+256*mem[0xb4+i] for i in range(len(states))],max(0,mem[9]-1)
    cpu.step()
   raise AssertionError('NES health routine did not finish')
  phases=[('active',0,0,0),('departing',3,37,0),('arriving',9,255,0),('exiting',4,0,1)]
  for count in (1,2):
   for phase in phases:
    for second in (phases if count==2 else phases[:1]):
     for health in (0,1,771):
      for clock in (0,30):
       put('SPIRAM',97088,bytes(2048));call('NesCache',((24,1),))
       write('player_count',count);write('game_frame',0,2);write('health_clock',clock)
       for who,item in enumerate((phase,second)):
        if who:call('PlayerSwap')
        write('player_health',health if who==0 else 9,2)
        write('player_teleport',item[2]);write('player_exit',item[3])
        if who:call('PlayerSwap')
       expected,expected_clock=oracle([p[1] for p in (phase,second)[:count]],[health,9][:count],clock)
       call('HealthTick',((24,1),))
       actual=[read('player_health',2)]
       if count==2:call('PlayerSwap');actual.append(read('player_health',2));call('PlayerSwap')
       assert actual==expected,(count,phase,second,health,clock,expected,actual)
       assert read('health_clock')==expected_clock,(phase,clock,read('health_clock'),expected_clock)
       cases.append(dict(players=count,phase=phase[0],other_phase=second[0] if count==2 else None,health=health,clock=clock,result=actual,result_clock=expected_clock))
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,scope='120 native/NES passive-health cases: both teleport phases and exits, independent two-player exemptions, zero/one/ordinary health, drain/reset and non-drain clock ticks.')
  (ROOT/'build/health5582-native.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'health drain cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
