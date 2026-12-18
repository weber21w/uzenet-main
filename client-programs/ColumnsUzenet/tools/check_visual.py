"""Visual smoke test using the current emulator (the old UART fixture has stale screenshots)."""
import sys,subprocess,os,time,socket,json
from pathlib import Path
r=Path(__file__).resolve().parents[1];s=r.parents[2]/'uzebox-master/demos/SFA2'
sys.path.insert(0,str(s/'tools'));from emulator_api import Api
name=sys.argv[1] if len(sys.argv)>1 else 'ColumnsNet'
sy={v[-1]:int(v[0],16) for l in subprocess.check_output(['avr-nm',str(r/'default'/f'{name}.elf')],text=True).splitlines() if len(v:=l.split())==3}
d=r/'default/visual-test'/name;d.mkdir(parents=True,exist_ok=True)
with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
(d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\n')
with (d/'emulator.log').open('w') as log:
 p=subprocess.Popen([os.environ.get('UZEBOX_EMULATOR',str(r.parents[2]/'cuzebox-dev-green-led/cuzebox-ex-main/cuzebox')),str(r/'default'/('COLUNET.UZE' if name=='ColumnsNet' else f'{name}.uze'))],cwd=d,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'},stdout=log,stderr=log)
 try:
  for _ in range(60):
   try:a=Api(port);break
   except OSError:time.sleep(.1)
  a.command('LOAD_ROM WAIT '+str(r/'default'/('COLUNET.UZE' if name=='ColumnsNet' else f'{name}.uze')));a.command('RUN_TO '+str(sy['DoTitle']//2));a.wait()
  a.frames(100)
  a.command('RESUME');time.sleep(.6);a.command('PAUSE');a.screenshot(d/'title.bmp');print('saved',d/'title.bmp')
  def press(mask):
   a.command(f'SET_INPUT 0 {mask} 4');a.frames(4);a.command('SET_INPUT 0 0 8');a.frames(8)
  press(8);a.frames(60)
  if name=='columns' and a.memory('SRAM',sy['game_state'],1)==bytes([0]):press(8);a.frames(60)
  state=a.memory('SRAM',sy['state'],1)[0]
  if state&128:press(8);a.frames(30)
  elif state&64:
   if a.memory('SRAM',sy['cursorpos'],1)[0]:press(16)
   press(8);a.frames(30)
  a.command('SET_INPUT 0 32 60');a.command('RESUME');time.sleep(.6);a.command('PAUSE');a.screenshot(d/'game.bmp')
  for image in ('title.bmp','game.bmp'):
   data=(d/image).read_bytes();start=int.from_bytes(data[10:14],'little')
   assert sum(len(set(data[k:k+3]))>1 for k in range(start,len(data)-2,3))>100, 'No colored game pixels in '+image
  print('Title and local gameplay screenshots contain colored game pixels')
  a.close()
 finally:p.terminate();p.wait()
