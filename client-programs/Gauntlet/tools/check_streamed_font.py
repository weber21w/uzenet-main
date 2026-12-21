"""Streamed font in the controller-driven level picker."""
import json,socket,subprocess,time,shutil
from PIL import Image
from check_emulator import Api,ROOT,OUT

def main():
 d=ROOT/'build/font2842-avr';d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL*.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','FRNT*.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(d/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None;report={'passed':False}
 try:
  end=time.monotonic()+20
  while api is None:
   try:api=Api(port,skip_frontend=False)
   except OSError:
    if time.monotonic()>end:raise
    time.sleep(.1)
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def press(mask,frames=80):
   api.command(f'SET_INPUT 0 {mask} 5');api.frames(frames)
  run('gauntlet_frontend_ready');press(8);assert read('gauntlet_frontend')==2
  press(256);assert read('gauntlet_frontend')==3
  api.command('SET_INPUT 0 256 1000');run('gauntlet_level_select_ready');api.command('SET_INPUT 0 0 1000')
  font=json.loads((ROOT/'tools/hud_font.json').read_text());cases=[]
  for key in (0,128,16,64):
   if key:press(key,10)
   api.command('STEP_INTO');run('gauntlet_level_select_ready')
   level=read('gauntlet_level');value=level+1
   expected=bytearray(256)
   for y in range(7):
    for x,c in enumerate((15,16,17,16,15)):expected[y*32+11+x]=font[c][y]
    n=value
    for x in range(3):expected[y*32+19-x]=font[n%10][y];n//=10
   assert api.memory('SRAM',sym['s240_pair_lut']&4095,256)==expected,level
   cases.append(level)
  import hashlib
  report=dict(passed=True,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),level_picker_values=cases,font_bytes=160,scope='Controller-driven title/player-count/hero flow into level picker; complete text raster bytes match original font for four selections.')
  (ROOT/'build/font2842-avr.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
