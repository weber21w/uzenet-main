#!/usr/bin/env python3
"""Controller-only full orbit, cue/physics freeze and AVR pacing measurements."""
import argparse,hashlib,json,os,shutil,socket,subprocess,time
from pathlib import Path
from PIL import Image
from test_uzenet_live_match import Api,ROOT
from capture_spi_frame import capture_spi

def main():
 p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--work-dir',type=Path,required=True);a=p.parse_args()
 w=a.work_dir.resolve();w.mkdir(parents=True,exist_ok=False)
 for ext in ('uze','elf'):shutil.copy2(ROOT/f'default/3dBilliars.{ext}',w/f'tested.{ext}')
 syms={}
 for line in subprocess.check_output(['avr-nm','-S',str(w/'tested.elf')],text=True).splitlines():
  f=line.split()
  if len(f)==4 and f[0].startswith('0080'):syms[f[3].split('.lto_priv')[0]]=(int(f[0],16)-0x800000,int(f[1],16))
  elif len(f)==3 and f[2]=='__bss_end':syms[f[2]]=(int(f[0],16)-0x800000,0)
 cfg=w/'config.cfg';cfg.write_text('ResidentBootloader="0"\nSerialEnabled="0"\nFrameRateLimiter="0"\nFrameMerge="0"\nRenderPath="3"\n')
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 log=(w/'emulator.log').open('w');api=None;frames=[];worst=0
 proc=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--unthrottled','--config',str(cfg),'--api-port',str(port),str(w/'tested.uze')],cwd=w,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log)
 report=dict(passed=False,rom_sha256=hashlib.sha256((w/'tested.uze').read_bytes()).hexdigest(),controller_only=True,state_writes=0,hardware_tested=False)
 try:
  for _ in range(100):
   try:api=Api(port);break
   except OSError:time.sleep(.1)
  assert api;api.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
  def raw(n):address,size=syms[n];return api.memory('SRAM',address,size)
  def val(n):return int.from_bytes(raw(n),'little')
  def run(n):
   nonlocal worst
   api.frames(n);assert not api.command('WATCH HIT')['hit'];worst=max(worst,val('gBitmapRenderFields'))
  def pad(m):api.command(f'SET_INPUT 0 {m} 1000000')
  def press(m,state):
   pad(m)
   for _ in range(600):
    run(2)
    if val('gState')==state:break
   else:raise AssertionError(('state',state,val('gState')))
   pad(0);run(12)
  def snap(label):
   path=w/f'{label}.png';capture_spi(api,syms['bitmap_front'][0],path,ROOT/'docs/validation/flat3d_palette.json');return Image.open(path).convert('RGB')
  run(240)
  for _ in range(100):
   if val('gBitmapFrames')>=2:break
   run(30)
  else:raise AssertionError('Boot did not complete')
  report['boot_fields']=api.command('GET_FRAME')['frame']
  end=syms['__bss_end'][0];api.command(f'WATCH SET 0 SRAM W {end} {end+63}');api.command('WATCH SET 1 SRAM W 3952 3967')
  seen=set();ticks=val('gPhysicsTicks');start=api.command('GET_FRAME')['frame']
  for i in range(160):
   run(6)
   published=api.memory('SPIRAM',val('bitmap_front')*16384+13616+80,1)[0]
   assert published&64 and val('gState')==0
   seen.add(published&63)
   if i%2==0:frames.append(snap(f'orbit-title-{i:03}'))
  fields=api.command('GET_FRAME')['frame']-start;rate=((val('gPhysicsTicks')-ticks)&65535)*60/fields
  report.update(title_views_seen=sorted(seen),title_physics_hz=round(rate,3),maximum_render_fields=worst)
  assert len(seen)==64,('title poses',len(seen))
  assert 21<=rate<=23,('title pacing',rate)
  press(8,3);press(2,4);run(80)
  setup=(raw('gBall'),raw('gM'),raw('gFineQuarter'));before=val('camera_pose');seen={before};wrapped=False
  pad(2048|128)
  for i in range(700):
   run(2);pose=val('camera_pose');seen.add(pose);wrapped|=pose<before;before=pose
   assert setup==(raw('gBall'),raw('gM'),raw('gFineQuarter')),'Camera changed gameplay'
   if len(seen)==64 and wrapped:break
  pad(0);run(12);assert len(seen)==64 and wrapped,('manual poses',len(seen),wrapped)
  report.update(manual_views_seen=sorted(seen),manual_wrap=True,camera_preserves_game_state=True)
  # Center, rotate away, then fire while a camera step may be due.
  pad(2048|16);run(240);pad(0);run(12);assert val('camera_pose')==0
  pad(16);run(400);pad(0);run(12);assert raw('gM')[9]==250
  pad(2048|128);run(18);pad(0);run(2);press(2,9);frozen=val('camera_pose');active=False;first=None
  for _ in range(1000):
   run(4);assert val('camera_pose')==frozen,'Camera moved during shot'
   if val('gState')==10:
    active=True
    if first is None:first=(val('gPhysicsTicks'),api.command('GET_FRAME')['frame'])
   if active and val('gState') not in (9,10,11):break
  else:raise AssertionError('Shot did not settle')
  assert active
  ticks=(val('gPhysicsTicks')-first[0])&65535;fields=api.command('GET_FRAME')['frame']-first[1]
  rate=ticks*60/fields;assert rate>=21.5,('maximum break pacing',rate)
  report.update(maximum_break_physics_hz=round(rate,3),maximum_break_ticks=ticks)
  report.update(passed=True,shot_camera_freeze=True,maximum_render_fields=worst,watch_hits=0,static_guard_bytes=64,main_stack_margin_watch_bytes=16)
 except BaseException as e:report['failure']=repr(e);raise
 finally:
  if frames:
   frames=[im.resize((768,544),Image.Resampling.NEAREST) for im in frames]
   frames[0].save(w/'orbit-title.gif',save_all=True,append_images=frames[1:],duration=200,loop=0)
  (w/'result.json').write_text(json.dumps(report,indent=2)+'\n')
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait(timeout=10);log.close()
 print(json.dumps(report))
if __name__=='__main__':main()
