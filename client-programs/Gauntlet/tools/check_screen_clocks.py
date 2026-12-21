"""Exercise native route/result screens and real SD loads with sampled inputs."""
import hashlib,json,shutil,socket,subprocess,time
from check_emulator import Api,ROOT,OUT

def main():
 d=ROOT/'build/screen-clock-check';d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','*.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(d/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None;report=dict(passed=False,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
 try:
  end=time.monotonic()+20
  while api is None:
   try:api=Api(port)
   except OSError:
    if time.monotonic()>end:raise
    time.sleep(.1)
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n],z),'little')
  def write(n,v,z=1):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v.to_bytes(z,'little'))))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def sample(mask):
   # Inject at the same latched-controller boundary used by the NES oracle;
   # never edit the counter or skip any screen/loader instructions.
   run('ReadJoypad');write('joypad1_status_lo',mask,2);write('joypad2_status_lo',0,2);api.command('STEP_INTO')
  guards=[]
  def load(results=False):
   api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
   start=sym['__bss_end']&65535;end=min(4352,api.command('READ_REGS')['sp']-64)
   api.command(f'WRITE_MEM SRAM {start&4095} '+' '.join(['165']*(end-start)))
   write('game_frame',41);write('player_transition',1);write('gauntlet_level_request',4)
   region=json.loads((OUT/'level1.json').read_text())['regions']['LEVEL_NES_RAM']
   value=api.memory('SPIRAM',region+0xc4,1)[0]
   api.command(f'WRITE_MEM SPIRAM {region+0xc4} {value|16 if results else value&239}')
   api.command('STEP_INTO');run('RouteTick' if results else 'gauntlet_route_ready')
   return start,end
  def guard(bounds):
   start,end=bounds;data=api.memory('SRAM',start,end-start)
   untouched=next((i for i,b in enumerate(data) if b!=165),len(data));guards.append(untouched)
   assert untouched>=64,('screen stack guard',untouched)
  route=[]
  for delay in (0,4,260):
   bounds=load();assert read('game_frame')==41
   # Directional inputs do not confirm the NES route screen.
   for _ in range(delay):sample(128);run('RouteTick')
   sample(256);run('RouteTick');sample(0);run('gauntlet_level_loaded')
   assert read('game_frame')==(41+delay+2)&255
   run('MonstersTick');assert read('game_frame')==(41+delay+2)&255
   guard(bounds);route.append(dict(delay=delay,phase=read('game_frame')))
  results=[]
  for timeout in (False,True):
   bounds=load(True);assert read('room_frames',2)==1800 and read('game_frame')==8
   if timeout:write('room_frames',1,2) # Boundary fixture for timeout saturation.
   sample(0 if timeout else 8);run('RouteTick')
   for frame in range(32):
    sample(0);run('RouteTick')
   remaining=0 if timeout else 1767
   assert read('room_frames',2)==remaining and read('game_frame')==remaining&255
   for _ in range(5):
    sample(8);run('RouteTick');assert read('game_frame')==remaining&255
   sample(0);run('gauntlet_route_ready')
   assert read('game_frame')==(remaining+1)&255
   sample(256);run('RouteTick');sample(0);run('gauntlet_level_loaded');run('MonstersTick')
   assert read('game_frame')==(remaining+3)&255
   guard(bounds);results.append(dict(timeout=timeout,phase=read('game_frame')))
  bounds=load(True);api.command('SET_INPUT 0 0 1000');api.frames(60);run('RouteTick')
  assert not read('s240_error') and read('s240_enabled')
  api.screenshot(d/'results-stats.png');guard(bounds)
  report.update(passed=True,route=route,results=results,stack_guards=guards,loading_does_not_advance_phase=True,
                scope='Real native screen flow/SD loading; inputs injected at ReadJoypad. Treasure flag and timeout boundary are explicit fixtures; artwork uses existing stats screen.')
 except Exception as exc:report['error']=repr(exc);raise
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close();(d/'report.json').write_text(json.dumps(report,indent=2))
 print(json.dumps(report,indent=2))

if __name__=='__main__':main()
