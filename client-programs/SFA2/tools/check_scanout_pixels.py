"""Compare real CUzeBox SPI/AVR beam output to all stored framebuffer pixels."""
import sys,os,time,socket,subprocess,json,hashlib
from pathlib import Path
sys.path.insert(0,'tools')
from emulator_api import Api
R=Path(__file__).resolve().parents[1]; O=Path(os.environ.get('SFA2_NET_TEST_OUT',R/'build/audio-fifo')); D=O/'edge-test';D.mkdir(exist_ok=True)
p=D/'SFA2.uze';p.unlink(missing_ok=True);os.link(O/'SFA2.uze',p)
sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
(D/'config.cfg').write_text('ApiServer=1\nApiServerPort=63381\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
proc=subprocess.Popen([os.environ.get('CUZEBOX','/mnt/c/cuzebox-ex-main/cuzebox'),str(p)],cwd=D,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
try:
 for _ in range(100):
  try:a=Api(63381,False);break
  except OSError:time.sleep(.1)
 a.command('LOAD_ROM WAIT '+str(p));a.combat_boot(sym)
 # SD loading may exceed the normal short-step wall-clock allowance on a
 # busy host. Simulated raster timing is still checked pixel by pixel below.
 a.command(f'RUN_TO {sym["walk_presented"]//2}');a.wait(180);a.command('STEP_INTO');a.frames(10)
 a.command('VIDEO_BEAM ENABLE')
 def goto(label):
  a.command('STEP_INTO');a.command(f'RUN_TO {sym[label]//2}');a.wait()
 scenes=[]
 for scene in ('combat','versus'):
  if scene=='versus':
   a.command(f'WRITE_MEM SRAM {sym["game_menu"]&4095} 3')
   a.command(f'WRITE_MEM SRAM {sym["game_prefight"]&4095} 167 1')
   a.command('STEP_INTO');a.frames(75)
   # Asset loading can outlast the frame allowance; wait for both buffers
   # and then let the Z transition finish before testing the VS artwork.
   for _ in range(3):goto('walk_presented')
   a.command('STEP_INTO');a.frames(60)
  goto('walk_video')
  assert a.memory('SRAM',sym['walk_ready'],1)==b'\1'
  assert a.memory('SRAM',sym['walk_error'],1)==b'\0'
  ptr=int.from_bytes(a.memory('SRAM',sym['walk_scanstart'],2),'little');rows=a.memory('SRAM',ptr,354)
  pal=a.memory('SRAM',sym['walk_palette'],16)
  data=b''.join(a.memory('SPIRAM',int.from_bytes(rows[i:i+3],'big'),80) for i in range(0,354,3))
  for y in range(118):
   goto('walk_end')
   beam=a.command('VIDEO_BEAM READ')['pixels']
   expected=[pal[(v>>s)&15] for v in data[y*80:(y+1)*80] for s in (4,0)]
   # DAC writes begin at cycle 292; sample the complete nine-clock hold.
   for x,color in enumerate(expected):
    count=6 if x==159 else 9 # Three remaining clocks follow walk_end's WAIT.
    assert beam[292+x*9:292+x*9+count]==[color]*count,(scene,y,x,color,beam[292+x*9:292+x*9+count])
  scenes.append(scene);print(scene+': 118 rows, all 160 pixels match',flush=True)
 (O/'scanout-pixel-checks.json').write_text(json.dumps(dict(passed=True,scenes=scenes,rows=118,pixels=160,pixel_cycles=9,flash_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest()),indent=2)+'\n')
finally:
 if 'a' in globals():a.close()
 proc.terminate();proc.wait()

