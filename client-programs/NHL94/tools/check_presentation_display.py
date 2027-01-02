#!/usr/bin/env python3
"""Compare actual AVR UI pixels in both flash phases with a full compositor."""
import argparse,json,os,shutil,socket,subprocess,sys
from pathlib import Path
import numpy as np
from PIL import Image
from presentation_reference import under,over,arrays,point
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);p.add_argument('--emulator',type=Path,required=True);p.add_argument('--out',type=Path,required=True);a=p.parse_args();build=a.build.resolve();emu=a.emulator.resolve();out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
shutil.copyfile(build/'NHL94.UZE',out/'NHL94.UZE');(out/'config.cfg').write_text('RenderPath=3\nInputKbUzEm=0\nResidentBootloader=0\nSpiRamPagesMode=0\nUartProfile="1"\n')
cache=build/'emulator/config.cfg.esp-flash.bin'
if cache.exists():shutil.copyfile(cache,out/'config.cfg.esp-flash.bin')
syms={}
for row in subprocess.check_output(['avr-nm','-S',str(build/'NHL94.elf')],text=True).splitlines():
 f=row.split()
 if len(f)==4 and f[2].lower() in ['b','d']:syms[f[3]]=(int(f[0],16)-0x800000,int(f[1],16))
 elif len(f)==3 and f[1].lower() in ['b','d']:syms[f[2]]=(int(f[0],16)-0x800000,1)
sys.path.insert(0,str(emu/'tools'));from cuzebox_api import CUzeBoxApi
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
log=(out/'run.log').open('w');proc=subprocess.Popen([str(emu/'cuzebox'),'--headless','--paused','--unthrottled','--no-update-check','--api-port',str(port),'--config',str(out/'config.cfg'),'--data-dir',str(out/'user-data'),str(out/'NHL94.UZE')],cwd=out,env={**os.environ,'SDL_AUDIODRIVER':'dummy','SDL_VIDEODRIVER':'dummy'},stdout=log,stderr=subprocess.STDOUT);api=CUzeBoxApi(port=port)
try:
 api.wait_ready(20)
 def cmd(t):
  r=api.command(t)
  if not r.get('ok'):raise RuntimeError((t,r))
  return r
 def mem(kind,at,n):return b''.join(bytes(cmd(f'READ_MEM {kind} {at+i} {min(128,n-i)}')['values']) for i in range(0,n,128))
 def read(n):return mem('SRAM',*syms[n])
 def num(n):return int.from_bytes(read(n),'little')
 def write(n,data):
  at,size=syms[n];assert len(data)<=size
  for i in range(0,len(data),64):cmd(f'WRITE_MEM SRAM {at+i} '+' '.join(map(str,data[i:i+64])))
 def frames(n):
  for i in range(0,n,240):cmd(f'RUN_FRAMES {min(240,n-i)}');api.wait_run_complete(60)
 frames(240);cmd('SET_INPUT 0 32 12');frames(18);cmd('CLEAR_INPUT 0');frames(8);cmd('SET_INPUT 0 8 4');frames(6);cmd('CLEAR_INPUT 0');frames(240)
 for _ in range(8):
  if num('nhl_ready') or num('nhl_error'):break
  frames(240)
 assert num('nhl_ready') and not num('nhl_error')
 frames(60);write('nhl_running',b'\0');frames(30);write('inflight',b'\0');frames(30)
 from pose_codec import pack_poses
 source=(ROOT/'assets/allposes.4bpp').read_bytes();resident=pack_poses(source);assert mem('SPIRAM',16384,len(resident))==resident
 pal=mem('SRAM',syms['nhl_palette'][0],16);rgb=np.array([(int(v&7)*255//7,int(v>>3&7)*255//7,int(v>>6)*255//3) for v in pal],np.uint8);font=arrays(build/'font.h','nhl_font');rink=(ROOT/'assets/rink.4bpp').read_bytes();results=[];pictures={}
 for name in ['faceoff','faceoff-drop','icon-passing','airborne-puck','icing','off-sides','penalty-minor','penalty-fighting','penalty-page1','penalty-page2','arena-north','arena-south']:
  snap=(build/'presentation-fixtures'/(name+'.bin')).read_bytes();write('nhl_snapshot',snap+snap);write('nhl_latest',b'\0');frames(24);found=set()
  for attempt in range(96):
   bank=num('video_high')//32;phase=read('old_flash')[bank]
   if phase not in found and read('copy')==snap:
    raw=mem('SPIRAM',bank*8192,6144);b=np.frombuffer(raw,np.uint8).reshape(96,64);actual=np.empty((96,128),np.uint8);actual[:,::2]=b>>4;actual[:,1::2]=b&15
    top=int.from_bytes(read('old_top')[bank*2:bank*2+2],'little',signed=True);col=int.from_bytes(read('old_x')[bank*2:bank*2+2],'little',signed=True);bg=np.array([list(rink[(top+y)*96+col:(top+y)*96+col+64]) for y in range(96)],np.uint8);ref=np.empty((96,128),np.uint8);ref[:,::2]=bg>>4;ref[:,1::2]=bg&15;under(ref,snap,phase)
    hist=read('history')[bank*60:(bank+1)*60];lut=read('pose_lut');pucks=[]
    for i in range(read('old_count')[bank]):
     x,y=hist[i*4:i*4+2];key=int.from_bytes(hist[i*4+2:i*4+4],'little');x=x if x<128 else x-256;y=y if y<128 else y-256
     if key==65535:pucks.append((x,y));continue
     frame=key&1023;palette=key>>10&3;flip=key>>12&3;packed=source[(frame-1)*312:frame*312]
     for yy in range(24):
      for xx in range(24):
       sx=23-xx if flip&1 else xx;sy=23-yy if flip&2 else yy;byte=packed[sy*13+sx//2];c=lut[palette*16+((byte&15) if sx&1 else byte>>4)]
       if c:point(ref,x+xx,y+yy,c)
    over(ref,snap,phase,ROOT/'assets',build,pucks)
    teams=['ANH','BOS','BUF','CGY','CHI','DAL','DET','EDM','FLA','HFD','LA','MTL','NJ','NYI','NYR','OTW','PHI','PIT','QUE','SJ','STL','TB','TOR','VAN','WSH','WPG','ASE','ASW']
    ht=teams[snap[270]] if snap[270]<28 else 'MTL';vt=teams[snap[271]] if snap[271]<28 else 'LA'
    pl=['P1','P2','P3','OT'][snap[8]-1 if 1<=snap[8]<=4 else 0]
    ref[:8]=1;seconds=int.from_bytes(snap[9:11],'little');hud=f'{vt} {snap[7]} {ht} {snap[6]} {pl} {seconds//60}:{seconds%60:02}';x=(128-len(hud)*4)//2
    for n,c in enumerate(hud):
     idx=ord(c)-48+1 if c.isdigit() else ord(c)-65+11 if 'A'<=c<='Z' else 37 if c==':' else 0
     for dy,row in enumerate(font[idx*5:idx*5+5]):
      for dx in range(3):
       if row&(4>>dx):point(ref,x+n*4+dx,1+dy,2)
    errors=int(np.count_nonzero(actual!=ref));im=Image.fromarray(rgb[actual]);im.save(out/f'{name}-phase-{phase}-native.png');im.resize((768,576),Image.Resampling.NEAREST).save(out/f'{name}-phase-{phase}-6x.png')
    if errors:Image.fromarray(rgb[ref]).resize((768,576),Image.Resampling.NEAREST).save(out/f'{name}-expected.png')
    assert errors==0,(name,phase,errors)
    pictures[name,phase]=actual.copy();results.append(dict(scene=name,phase=phase,pixel_mismatches=errors));found.add(phase)
   if len(found)==2:break
   frames(1)
  assert len(found)==2,(name,found)
  print(name,'both flash phases: exact pixels',flush=True)
 assert all(np.any(pictures[name,0]!=pictures[name,1]) for name in ['icon-passing','airborne-puck'])
 for n in ['nhl_error','nhl_uart_faults','video_misses']:assert num(n)==0,(n,num(n))
 result=dict(passed=True,actual_avr_framebuffer=True,scenes=len(results)//2,flash_phases=2,pixels_checked=len(results)*128*96,pixel_mismatches=0,incremental_transitions=True,resident_pose_bytes=len(resident),results=results,hardware_tested=False)
 (build/'presentation-display-check.json').write_text(json.dumps(result,indent=2)+'\n');(out/'presentation-display-check.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
finally:
 api.close();proc.terminate()
 try:proc.wait(timeout=5)
 except subprocess.TimeoutExpired:proc.kill();proc.wait()
 log.close()
