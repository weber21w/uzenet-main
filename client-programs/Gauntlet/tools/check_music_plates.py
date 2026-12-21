"""Compare native music states and verify cosmetic plate blinking."""
import json,socket,subprocess,time,shutil,sys
from PIL import Image
from check_emulator import Api,ROOT,OUT

def main():
 d=ROOT/'build/music-plates-check';d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL*.DAT','MUS*.DAT','DEMO.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','FRNT*.DAT','PAUSE.DAT','ROUTES.DAT'):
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
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def put(name,value,n=1):api.command(f'WRITE_MEM SRAM {sym[name]&4095} '+' '.join(map(str,value.to_bytes(n,'little'))))
  def step():
   api.command('STEP_INTO');run('MonstersTick');api.command('WRITE_REG R24 0');api.command('WRITE_REG R25 0');run('gauntlet_frame_ready')
  def decode(data):
   import struct
   pos=2;state=bytearray(16);frames=[]
   while data[pos]:
    duration,mask=struct.unpack_from('<BH',data,pos);pos+=3
    for n in range(16):
     if mask>>n&1:state[n]=data[pos];pos+=1
    frames.extend([bytes(state)]*duration)
   return frames
  run('gauntlet_frame_ready');tracks=[]
  for target,level in ((4,0),(5,0),(6,0),(7,0),(9,15),(10,3)):
   put('game_frame',target-4 if target<8 else 0,2);put('game_music_track',0)
   put('gauntlet_level_request',level);api.command('STEP_INTO');run('gauntlet_level_loaded');run('gauntlet_frame_ready')
   assert not read('s240_error') and read('game_music_track')==target,(target,read('game_music_track'))
   put('player_enabled',0);put('monster_work_limit',0)
   reference=decode((OUT/f'MUS{target:02d}.DAT').read_bytes())
   for _ in range(80):
    frame=read('game_music_frames',2)
    assert api.memory('SRAM',sym['music_state'],16)==reference[frame-1],(target,frame)
    step()
   tracks.append(target)
  report['native_scores_verified']=tracks
  put('gauntlet_level_request',10);api.command('STEP_INTO');run('gauntlet_level_loaded');run('gauntlet_frame_ready')
  put('player_enabled',1);put('monster_work_limit',0)
  cpu=(ROOT/'build/levels/010.cpu').read_bytes();slot=next(i for i in range(2,128) if cpu[0x400+i]==10)
  x,y=cpu[0x480+slot]//4,cpu[0x500+slot]//4;cell=y*64+x
  meta=json.loads((OUT/'level11.json').read_text())['regions'];base=meta['LEVEL_BASE_MAP'];states=set()
  before=api.memory('SPIRAM',11840+cell,2)
  # A foreground tile over the plate must survive both phases.
  api.command(f'WRITE_MEM SPIRAM {4128+cell} 200')
  for _ in range(34):
   step();states.add(api.memory('SPIRAM',base+cell,2))
   assert api.memory('SPIRAM',4128+cell,1)==bytes([200])
   assert api.memory('SPIRAM',11840+cell,2)==before
   assert api.memory('SPIRAM',88384+cell,2)==bytes(2)
  assert len(states)==2,states
  report['plate_blinks_without_collision_or_actor_changes']=True
  report['passed']=True

 finally:
  (d/'report.json').write_text(json.dumps(report,indent=2))
  if api:api.close()
  proc.terminate();proc.wait();log.close()
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()

