"""Native rank-screen input, timeout, frozen-world and stack regression."""
import hashlib,json,shutil,socket,subprocess,time
from check_emulator import Api,ROOT,OUT

def main():
 d=ROOT/'build/rank17489/screen';d.mkdir(parents=True,exist_ok=True)
 for pattern in ('GAUNT128.UZE','*.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(ROOT/'default/cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None;report=dict(passed=False,cases=[])
 try:
  deadline=time.monotonic()+30
  while api is None:
   try:api=Api(port)
   except OSError:
    if time.monotonic()>deadline:raise
    time.sleep(.1)
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  def write(n,v,z=1):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v.to_bytes(z,'little'))))
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def sample(mask):
   run('ReadJoypad');write('joypad1_status_lo',mask,2);write('joypad2_status_lo',0,2);api.command('STEP_INTO')
  for timeout in (False,True):
   api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('MonstersTick')
   sp=api.command('READ_REGS')['sp']
   api.command(f'WRITE_MEM SRAM {(sp+1)&4095} '+' '.join(map(str,(sym['RankScreen']//2).to_bytes(2,'big'))))
   api.command('STEP_INTO');run('RankScreen');api.command('WRITE_MEM IO 93 '+str(sp&255)+' '+str(sp>>8))
   api.command(f'WRITE_MEM SRAM {(sp+1)&4095} '+' '.join(map(str,(sym['PlayerOtherClass']//2).to_bytes(2,'big'))))
   write('player_class',3);write('player_rank',1);write('player_health',675,2);write('room_frames',1234,2)
   # Equal displayed maxima make timeout reachable without a long count-up.
   limit=940 if timeout else 820
   api.command(f'WRITE_REG R24 {limit&255}');api.command(f'WRITE_REG R25 {limit>>8}')
   run('RouteTick');assert read('game_frame',2)==1800
   world=api.memory('SPIRAM',0,127257);tick=read('monster_tick',2)
   for i in range(3):sample(8);run('RouteTick');assert read('game_frame',2)==1800-i
   sample(0);run('RouteTick')
   if timeout:write('game_frame',1,2)
   sample(0 if timeout else 8);run('RouteTick')
   for _ in range(32):sample(0);run('RouteTick')
   remaining=0 if timeout else 1764
   assert read('game_frame',2)==remaining
   for _ in range(3):sample(8);run('RouteTick');assert read('game_frame',2)==remaining
   sample(0);run('PlayerOtherClass')
   assert read('player_health',2)==675 and read('room_frames',2)==1234 and read('monster_tick',2)==tick
   assert api.memory('SPIRAM',0,127257)==world
   assert not read('s240_error') and not (read('hud_valid')&128)
   report['cases'].append(dict(timeout=timeout,remaining=remaining,health_unchanged=True,world_unchanged=True,treasure_room_timer_unchanged=True))
  report.update(passed=True,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close();(d/'report.json').write_text(json.dumps(report,indent=2)+'\n')
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()
