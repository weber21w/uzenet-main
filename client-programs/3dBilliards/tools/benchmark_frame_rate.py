#!/usr/bin/env python3
from pathlib import Path
import sys,os,subprocess,socket,time,json,hashlib,shutil
sys.path.insert(0,str(Path(__file__).resolve().parent))
from test_uzenet_live_match import Api
import argparse
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,default=Path(__file__).resolve().parents[1]);p.add_argument('--work-dir',type=Path,required=True);p.add_argument('--emulator',type=Path,required=True);p.add_argument('--profile',action='store_true');args=p.parse_args()
root=args.root.resolve();w=args.work_dir.resolve();w.mkdir(parents=True,exist_ok=False)
for ext in ('uze','elf'):shutil.copy2(root/f'default/3dBilliards.{ext}',w/f'tested.{ext}')
syms={}
for line in subprocess.check_output(['avr-nm','-S',str(w/'tested.elf')],text=True).splitlines():
 f=line.split()
 if len(f)==4 and f[0].startswith('0080'):syms[f[3].split('.lto_priv')[0]]=(int(f[0],16)-0x800000,int(f[1],16))
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
cfg=w/'config.cfg';cfg.write_text('ResidentBootloader="0"\nSerialEnabled="0"\nFrameRateLimiter="0"\nFrameMerge="0"\nRenderPath="3"\n')
log=(w/'emulator.log').open('w');proc=subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--unthrottled','--config',str(cfg),'--api-port',str(port),str(w/'tested.uze')],cwd=w,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log);api=None
r=dict(rom_sha256=hashlib.sha256((w/'tested.uze').read_bytes()).hexdigest(),hardware_tested=False,controller_only=True,state_writes=0,camera_rate_method='committed framebuffer pose changes sampled every video field')
try:
 for _ in range(100):
  try:api=Api(port);break
  except OSError:time.sleep(.1)
 assert api;api.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
 def raw(n):a,size=syms[n];return api.memory('SRAM',a,size)
 def val(n):return int.from_bytes(raw(n),'little')
 def run(n):api.frames(n)
 def pad(n):api.command(f'SET_INPUT 0 {n} 1000000')
 def displayed_pose():return api.memory('SPIRAM',val('bitmap_front')*16384+13616+80,1)[0]&63
 def snap():return (api.command('GET_FRAME')['frame'],val('gBitmapFrames'),val('gPhysicsTicks'),displayed_pose())
 def delta(a,b):
  sec=(b[0]-a[0])/60
  return dict(seconds=round(sec,3),new_frames=(b[1]-a[1])&65535,render_fps=round(((b[1]-a[1])&65535)/sec,3),physics_hz=round(((b[2]-a[2])&65535)/sec,3))
 def dump_profile(name):
  api.command('PROFILE OFF');samples=[]
  for start in range(0,32768,256):
   for reply in api.commands([f'READ_PROFILE {pc} 64' for pc in range(start,start+256,64)]):samples.extend(reply['samples'])
  assert len(samples)==32768
  (w/f'{name}-profile.json').write_text(json.dumps(samples))
 def press(mask,state):
  pad(mask)
  for _ in range(500):
   run(2)
   if val('gState')==state:break
  else:raise AssertionError((mask,state,val('gState')))
  pad(0);run(8)
 run(450);assert val('gBitmapFrames')>=2 and val('gState')==0
 a=snap();last=a[3];turns=0;view_changes=0;largest_jump=0
 for _ in range(900):
  run(1);pose=displayed_pose();jump=(pose-last)&63;turns+=jump;view_changes+=pose!=last;largest_jump=max(largest_jump,jump);last=pose
 b=snap();r['title_demo']=delta(a,b);r['title_demo']['camera_steps_per_second']=round(turns/15,3);r['title_demo']['camera_view_updates_per_second']=round(view_changes/15,3);r['title_demo']['largest_view_jump']=largest_jump
 press(8,3);press(2,4);run(100)
 pad(2048|16);run(240);pad(0);run(12);assert val('camera_pose')==0
 a=snap();last=a[3];turns=0;view_changes=0;largest_jump=0;pad(2048|128)
 if args.profile:api.command('PROFILE CLEAR');api.command('PROFILE ON')
 for _ in range(600):
  run(1);pose=displayed_pose();jump=(pose-last)&63;turns+=jump;view_changes+=pose!=last;largest_jump=max(largest_jump,jump);last=pose
 if args.profile:dump_profile('camera')
 pad(0);b=snap();r['manual_camera']=delta(a,b);r['manual_camera']['camera_steps_per_second']=round(turns/10,3);r['manual_camera']['camera_view_updates_per_second']=round(view_changes/10,3);r['manual_camera']['largest_view_jump']=largest_jump
 pad(2048|16);run(240);pad(0);run(12);assert val('camera_pose')==0
 pad(16);run(400);pad(0);run(12);assert raw('gM')[9]==250
 press(2,9)
 for _ in range(100):
  if val('gState')==10:break
  run(1)
 else:raise AssertionError('No physics')
 a=mark=snap();windows=[]
 if args.profile:api.command('PROFILE CLEAR');api.command('PROFILE ON')
 for i in range(300):
  run(6)
  if args.profile and i==29:dump_profile('break-opening')
  if (i+1)%10==0:
   n=snap();windows.append(delta(mark,n));mark=n
  if val('gState') not in (10,11):break
 b=snap();r['maximum_break']=delta(a,b);r['maximum_break']['one_second_windows']=windows
 r['maximum_break']['minimum_one_second_fps']=min(x['render_fps'] for x in windows)
 r['maximum_break']['maximum_one_second_fps']=max(x['render_fps'] for x in windows)
 r['video_output_hz']=60;r['passed']=True
 (w/'result.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
finally:
 if api:api.close()
 if proc.poll() is None:proc.terminate()
 proc.wait(timeout=10);log.close()
