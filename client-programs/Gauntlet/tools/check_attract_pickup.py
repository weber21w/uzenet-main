"""Check attract entry/exit and the ROM midpoint treasure pickup edge case."""
import json,socket,subprocess,time,shutil,sys
from PIL import Image
from check_emulator import Api,ROOT,OUT

def main():
 d=ROOT/'build/attract-pickup-check';d.mkdir(exist_ok=True)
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
   try:api=Api(port,skip_frontend='--pickup-only' in sys.argv)
   except OSError:
    if time.monotonic()>end:raise
    time.sleep(.1)
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  if '--pickup-only' not in sys.argv:
   run('gauntlet_frontend_ready')
   # Idle title enters the original elf demo without the debug level picker.
   run('gauntlet_frame_ready')
   assert read('gauntlet_demo') and read('gauntlet_level')==100 and read('player_class')==3
   assert read('player_health',2)<=820 and not read('s240_error')
   report['idle_demo_started']=True
   api.frames(80);api.screenshot(d/'attract.png')
   api.command('SET_INPUT 0 8 3');api.frames(4)
   run('gauntlet_frontend_ready')
   assert not read('gauntlet_demo') and read('gauntlet_frontend')==1
   report['button_exits_demo']=True
   # Let the complete recording finish and verify automatic return as well.
   run('gauntlet_frame_ready');assert read('gauntlet_demo')
   run('gauntlet_frontend_ready');assert not read('gauntlet_demo')
   report['recording_returns_to_title']=True
   api.close();api=None;proc.terminate();proc.wait()
   # Test real native pickups on the same positions as the ROM probe.
   proc=subprocess.Popen([str(d/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
   end=time.monotonic()+20
   while api is None:
    try:api=Api(port)
    except OSError:
     if time.monotonic()>end:raise
     time.sleep(.1)
  def put(name,value,n=1):api.command(f'WRITE_MEM SRAM {sym[name]&4095} '+' '.join(map(str,value.to_bytes(n,'little'))))
  pickups=[]
  for x in (198,200,202):
   api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
   put('player_px',x,2);put('player_py',208,2)
   for tick in range(100):
    api.command('STEP_INTO');run('MonstersTick');api.command('WRITE_REG R24 32');api.command('WRITE_REG R25 0');run('gauntlet_frame_ready')
   value=read('player_treasure',2);assert value==(10 if x==200 else 5),(x,value,read('player_px',2),read('player_py',2),read('gauntlet_level'),read('player_health',2),read('player_enabled'))
   pickups.append(dict(x=x,treasure=value))
  report['midpoint_pickups_match_rom']=pickups
  report['passed']=True

 finally:
  (d/'report.json').write_text(json.dumps(report,indent=2))
  if api:api.close()
  proc.terminate();proc.wait();log.close()
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()

