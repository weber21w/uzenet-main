"""Native automatic treasure-results completion and route phase."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
import sys,check_emulator
OUT=ROOT/(sys.argv[1] if len(sys.argv)>1 else 'default');check_emulator.OUT=OUT

def main():
 d=ROOT/'build/results17577/native';d.mkdir(exist_ok=True)
 for pattern in ('GAUNT128.UZE','LVL*.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):
   target=d/p.name
   if target.exists():target.unlink()
   if p.suffix=='.DAT':target.hardlink_to(p.resolve())
   else:shutil.copy2(p,target)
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
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def step(mask=0):
   api.command(f'SET_INPUT 0 {mask} 20');api.command('STEP_INTO');run('gauntlet_update_begin');run('gauntlet_frame_ready')
  def sample(mask):
   run('ReadJoypad');write('joypad1_status_lo',mask,2);write('joypad2_status_lo',0,2);api.command('STEP_INTO');run('RouteTick')
  cases=[]
  for held,skip in ((0,False),(3,False),(0,True),(3,True)):
   api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
   start_health=700 if skip else 819
   for name,value,size in [('gauntlet_level',23,1),('gauntlet_level_request',24,1),('player_transition',1,1),('player_count',1,1),('player_exit',1,1),('player_class',3,1),('player_rank',0,1),('player_health',start_health,2)]:write(name,value,size)
   put('SPIRAM',97088+0xc4,bytes([16]))
   api.command('SET_INPUT 0 0 120');api.command('STEP_INTO');run('RouteTick')
   assert read('room_frames',2)==1800 and api.command('READ_REGS')['regs'][24]==2
   sample(8 if held else 0)
   for i in range(held):
    assert read('player_health',2)==start_health
    sample(8 if i+1<held else 0)
   assert read('room_frames',2)==1800-held and read('player_health',2)==start_health
   samples=[];count=1 if skip else 2
   for i in range(count+32):
    assert api.command('READ_REGS')['regs'][24]==1,('ended early',held,skip,i)
    sample(8 if skip and i==0 else 0)
    samples.append(dict(frame=i+1,health=read('player_health',2),countdown=read('room_frames',2)))
   expected=1800-held-count-32
   assert api.command('READ_REGS')['regs'][24]==2
   assert read('room_frames',2)==expected
   assert read('player_health',2)==(701 if skip else 820)
   run('ReadJoypad');write('joypad1_status_lo',0,2);api.command('STEP_INTO');run('gauntlet_route_ready')
   assert read('game_frame')==(expected+1)&255 and read('player_health',2)==820
   cases.append(dict(held_ticks=held,skip=skip,remaining=expected,route_phase=read('game_frame'),health=820,samples=samples))
  import hashlib
  report=dict(passed=True,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,scope='Initial unclocked poll; health frozen during held-Start release; automatic and Start-skipped count-up;32-frame tail and refill, using accepted controller inputs.')
  (ROOT/'build/results17577/native.json').write_text(json.dumps(report,indent=2)+'\n')
  print('Passed',len(cases),'results-screen input/countdown cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
