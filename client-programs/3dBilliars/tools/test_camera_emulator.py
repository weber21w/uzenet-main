#!/usr/bin/env python3
"""Controller-only camera sweep, precision/shot freeze, and completed-frame GIF."""
import argparse,hashlib,json,os,shutil,socket,subprocess,time
from pathlib import Path
from PIL import Image
from test_uzenet_live_match import Api,ROOT

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',type=Path,required=True);p.add_argument('--work-dir',type=Path,required=True);a=p.parse_args()
 work=a.work_dir.resolve();work.mkdir(parents=True,exist_ok=False)
 for suffix in ('uze','elf'):shutil.copyfile(ROOT/f'default/3dBilliars.{suffix}',work/f'tested.{suffix}')
 syms={}
 for line in subprocess.check_output(['avr-nm','-S',str(work/'tested.elf')],text=True).splitlines():
  f=line.split()
  if len(f)==4 and f[0].startswith('0080'):syms[f[3].split('.lto_priv')[0]]=(int(f[0],16)-0x800000,int(f[1],16))
  elif len(f)==3 and f[2]=='__bss_end':syms[f[2]]=(int(f[0],16)-0x800000,0)
 cfg=work/'config.cfg';cfg.write_text('ResidentBootloader="0"\nSerialEnabled="0"\nFrameRateLimiter="0"\nFrameMerge="0"\nRenderPath="3"\n')
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 log=(work/'emulator.log').open('w');api=None
 proc=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--unthrottled','--config',str(cfg),'--api-port',str(port),str(work/'tested.uze')],cwd=work,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log)
 report=dict(passed=False,rom_sha256=hashlib.sha256((work/'tested.uze').read_bytes()).hexdigest(),controller_only=True,state_writes=0,hardware_tested=False,checks={})
 frames=[];trace=[];capture=False;fields=0;worst=0;last_capture=0
 palette=json.loads((ROOT/'docs/validation/flat3d_palette.json').read_text());rgb=[((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85)for c in palette]
 try:
  for _ in range(100):
   try:api=Api(port);break
   except OSError:time.sleep(.1)
  assert api;api.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
  def raw(name):addr,size=syms[name];return api.memory('SRAM',addr,size)
  def val(name):return int.from_bytes(raw(name),'little')
  def angle():return int.from_bytes(raw('gM')[7:9],'little')
  def snap():
   front=val('bitmap_front');data=api.memory('SPIRAM',front*16384,13056)
   im=Image.new('RGB',(192,136));pixels=[]
   for y in range(136):
    for x in range(192):
     off=11424+y*12+(x>>1)if x<24 else y*84+((x-24)>>1);pair=data[off];pixels.append(rgb[pair&15 if x&1 else pair>>4])
   im.putdata(pixels);frames.append(im.resize((768,544),Image.Resampling.NEAREST))
   pose=api.memory('SPIRAM',front*16384+13616+80,1)[0]
   trace.append(dict(field=fields,pose=val('camera_pose'),published_pose=pose,angle=angle(),render_fields=val('gBitmapRenderFields')))
  def run(n):
   nonlocal fields,worst,last_capture
   while n:
    step=min(n,4)if capture else n;api.frames(step);fields+=step;n-=step
    assert not api.command('WATCH HIT')['hit']
    worst=max(worst,val('gBitmapRenderFields'))
    if capture and fields-last_capture>=4:snap();last_capture=fields
  def pad(mask):api.command(f'SET_INPUT 0 {mask} 1000000')
  def press(mask,state):
   pad(mask)
   for _ in range(300):
    run(2)
    if val('gState')==state:break
   else:raise AssertionError(('input/state',mask,state,val('gState')))
   pad(0);run(8)
  def turn(target):
   pad(129)
   for _ in range(2400):
    if angle()==target:break
    run(1)
   else:raise AssertionError(('aim target',target,angle()))
   pad(0);run(48)
  run(240)
  for _ in range(80):
   if val('gBitmapFrames')>=2:break
   run(20)
  else:raise AssertionError('Boot did not complete')
  end=syms['__bss_end'][0];api.command(f'WATCH SET 0 SRAM W {end} {end+63}');api.command('WATCH SET 1 SRAM W 3952 3967')
  press(8,3);press(2,4);balls=raw('gBall');capture=True;run(16)
  turn(90);assert val('camera_pose')==0,(angle(),val('camera_pose'))
  frames[-1].save(work/'camera-left.png')
  turn(270);assert val('camera_pose')==8,(angle(),val('camera_pose'))
  frames[-1].save(work/'camera-right.png')
  turn(0)
  assert val('camera_pose')==4
  assert raw('gBall')==balls,'Camera aiming altered ball state'
  report['checks']['opposite_camera_extremes_from_joypad_aim']=True
  report['checks']['camera_never_writes_ball_state']=True
  before=val('camera_pose');heading=angle();capture=False
  # A precision correction near the current heading must not move the camera.
  pad(128)
  for _ in range(80):
   run(1)
   if angle()!=heading:break
  pad(0);run(48);assert val('camera_pose')==before
  report['checks']['precision_aim_hysteresis']=True
  # Manual camera gestures must never change a shot setup or ball record.
  setup=raw('gM');fine=raw('gFineQuarter');capture=True
  for direction,target,label in [(64,0,'left'),(128,8,'right')]:
   pad(2048|direction)
   for _ in range(120):
    run(4)
    if val('camera_pose')==target:break
   else:raise AssertionError(('manual camera target',target,val('camera_pose')))
   pad(0);run(16)
   assert raw('gM')==setup and raw('gFineQuarter')==fine and raw('gBall')==balls
   frames[-1].save(work/f'manual-{label}.png')
  assert val('camera_goal')&16
  pad(2048|16);run(60);pad(0);run(12);assert val('camera_pose')==4
  assert raw('gM')==setup and raw('gFineQuarter')==fine
  pad(2048|32);run(8);pad(0);run(24);assert not(val('camera_goal')&16)
  report['checks']['manual_view_both_extremes_center_and_auto']=True
  report['checks']['manual_view_preserves_aim_power_and_ball_records']=True
  capture=False
  # Fire while the camera is still settling, rather than testing only rest.
  pad(129)
  for _ in range(600):
   run(1)
   if val('camera_pose')!=(val('camera_goal')&15):break
  else:raise AssertionError('Could not start an in-flight camera move')
  pad(0);pad(2)
  for _ in range(180):
   run(1)
   if val('gState')==9:break
  else:raise AssertionError('Shot did not start')
  pad(0);frozen=val('camera_pose');active=False
  for _ in range(600):
   run(4);assert val('camera_pose')==frozen,'View moved during the shot'
   if val('gState')==10:active=True
   if active and val('gState')not in(9,10,11):break
  else:raise AssertionError('Shot did not finish')
  assert active
  report['checks']['camera_frozen_through_stroke_and_physics']=True
  report['checks']['firing_during_camera_motion_locks_the_view']=True
  report.update(passed=True,watch_hits=0,static_guard_bytes=64,main_stack_margin_watch_bytes=16,maximum_render_fields=worst,camera_trace=trace)
 except BaseException as exc:
  report['failure']=repr(exc);raise
 finally:
  if frames:frames[0].save(work/'camera-sweep.gif',save_all=True,append_images=frames[1:],duration=[67]*len(frames),loop=0,optimize=False)
  (work/'result.json').write_text(json.dumps(report,indent=2)+'\n')
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait(timeout=10);log.close()
 print(json.dumps({k:v for k,v in report.items()if k!='camera_trace'}))
if __name__=='__main__':main()
