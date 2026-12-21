"""Pause cache ownership: full black before swaps, no simulation on stats tiles."""
import json,socket,subprocess,time,shutil,hashlib,sys
from check_emulator import Api,ROOT,OUT
import check_emulator as em

def main():
 level=int(sys.argv[1]) if len(sys.argv)>1 else 0
 d=ROOT/('build/pause-black-check'+(f'-{level+1}' if level else ''));d.mkdir(exist_ok=True)
 for pattern in ('Gauntlet.sym','GAUNT128.UZE','LVL*.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 em.OUT=d
 with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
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
  def read(n,size=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,size),'little')
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def advance(n):api.command('STEP_INTO');run(n)
  def step(buttons):
   api.command(f'SET_INPUT 0 {buttons} 300');advance('gauntlet_frame_ready')
  def video():
   return api.memory('SRAM',sym['s240_lut']&4095,1281)+b''.join(api.memory('SRAM',(sym['s240_workspace']+y*256)&4095,93)+api.memory('SRAM',(sym['s240_cache']+y*256)&4095,160) for y in range(8))
  def black_swap(show):
   run('PauseTransfer' if 'PauseTransfer' in sym else 'PauseLoad' if show else 'WorldPalette')
   assert not read('s240_enabled') and api.memory('IO',0x27,1)==b'\0', 'Tile swap before black'
   # Last complete frame must be black, not merely the next DDR setting.
   from PIL import Image
   api.screenshot(d/'black.bmp');im=Image.open(d/'black.bmp').convert('RGB')
   assert max(high for low,high in im.getextrema())==0,'Previous complete frame was not black'
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
  if level:
   api.command(f'WRITE_MEM SRAM {sym["gauntlet_level_request"]&4095} {level}')
   step(0);assert read('gauntlet_level')==level
  for cycle in range(3):
   # Controller reads are one field behind the foreground update.
   step(0);step(0)
   api.command('SET_INPUT 0 8 300');advance('PauseScreen')
   assert api.command('READ_REGS')['regs'][24]==1
   animation=api.memory('SPIRAM',127258,2048);font=api.memory('SPIRAM',130690,160)
   black_swap(True);run('gauntlet_frame_ready');assert read('monster_paused')==1 and read('hud_valid')&128
   stats=video()
   for _ in range(4):step(8);assert read('monster_paused')==1 and video()==stats
   step(0);step(0)
   tick=read('monster_tick',2)
   api.command('SET_INPUT 0 8 300');advance('PauseScreen')
   assert api.command('READ_REGS')['regs'][24]==0
   assert read('monster_tick',2)==tick,'Simulation touched stats cache before fade'
   assert video()==stats,'Stats cache corrupted before fade'
   black_swap(False);run('MonstersTick')
   assert api.memory('SPIRAM',127258,2048)==animation,'Pause damaged alternate CHR'
   assert api.memory('SPIRAM',130690,160)==font,'Pause damaged HUD font'
   assert read('sprite_count')==0,'Resume sprite cells still owned while simulation borrows their cache'
   assert read('s240_busy')==1 and not(read('hud_valid')&128),'Resume update lacks world/cache ownership'
   run('gauntlet_frame_ready');assert read('monster_paused')==0
   ids=api.memory('SRAM',sym['hud_glyph_ids']&4095,read('hud_glyph_count')&127)
   pairs=(OUT/'Gauntlet.bin').read_bytes()[sym['hud_pair']:sym['hud_pair']+4]
   for slot,c in enumerate(ids):
    if c>=20:continue
    bits=api.memory('SPIRAM',130690+c*8,8)
    for y,b in enumerate(bits):
     want=bytes(pairs[(b>>(6-x*2))&3] for x in range(4))
     got=api.memory('SRAM',(sym['s240_cache']+y*256+104+slot*4)&4095,4)
     assert got==want,('HUD glyph pixels after resume',cycle,slot,c,y,got.hex(),want.hex())
   for _ in range(4):step(8);assert read('monster_paused')==0
   api.screenshot(d/f'world-{cycle}.png')
  # New lower-panel actions use edges; B always returns, Start confirms Quit.
  step(0);step(0);api.command('SET_INPUT 0 8 300');advance('PauseScreen');run('gauntlet_frame_ready')
  step(0);step(0);step(128);step(128);assert read('hud_valid')==129
  row=api.memory('SRAM',(sym['s240_workspace']+6*256+62)&4095,31)
  assert [row[i] for i in (6,11,18,23)]==[128,128,248,252]
  api.screenshot(d/'pause-quit.png')
  step(0);step(0);step(1);step(1);assert read('monster_paused')==0
  step(0);step(0);api.command('SET_INPUT 0 8 300');advance('PauseScreen');run('gauntlet_frame_ready')
  assert read('hud_valid')==128
  step(0);step(0);step(128);step(128);step(0);step(0)
  api.command('WRITE_MEM SRAM '+str(sym['gauntlet_frontend_skip']&4095)+' 0')
  api.command('SET_INPUT 0 8 300');advance('gauntlet_frontend_ready')
  assert read('gauntlet_frontend')==1
  report=dict(passed=True,level=level+1,cycles=3,full_black_before_each_swap=True,stats_unchanged_until_fade=True,resume_update_locked=True,held_start_stable=True,hud_pixels_verified=True,back_quit_controls=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest())
 finally:
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n')
  if api:api.close()
  proc.terminate();proc.wait();log.close()
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()
