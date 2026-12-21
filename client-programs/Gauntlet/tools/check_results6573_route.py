"""Native automatic treasure-results completion and route phase."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/results6573-route';d.mkdir(exist_ok=True)
 for pattern in ('GAUNT128.UZE','LVL*.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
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
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
  for name,value,size in [('gauntlet_level',23,1),('gauntlet_level_request',24,1),('player_transition',1,1),('player_count',1,1),('player_exit',1,1),('player_class',3,1),('player_rank',0,1),('player_health',819,2)]:write(name,value,size)
  put('SPIRAM',97088+0xc4,bytes([16]))
  api.command('SET_INPUT 0 0 120');api.command('STEP_INTO');run('RouteTick')
  assert read('room_frames',2)==1800
  assert api.command('READ_REGS')['regs'][24]==2
  api.command('STEP_INTO');run('RouteTick') # initial unclocked release poll
  assert read('room_frames',2)==1800
  samples=[]
  for i in range(34):
   assert api.command('READ_REGS')['regs'][24]==1,('ended early',i)
   api.command('STEP_INTO');run('RouteTick')
   samples.append(dict(frame=i+1,health=read('player_health',2),countdown=read('room_frames',2)))
  assert api.command('READ_REGS')['regs'][24]==2,'still counting instead of leaving automatically'
  assert read('room_frames',2)==1766 and read('player_health',2)==820
  api.command('STEP_INTO');run('gauntlet_route_ready')
  assert read('game_frame')==231 and read('player_health',2)==820
  import hashlib
  report=dict(passed=True,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),samples=samples,route_entry_phase=read('game_frame'),scope='No Start input: elf819->820, two count-up frames plus32 tail frames, automatic route entry at phase231; derived from original results logic.')
  (ROOT/'build/results6573-route.json').write_text(json.dumps(report,indent=2)+'\n')
  print('Passed automatic results exit:34 counted frames; route phase231')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
