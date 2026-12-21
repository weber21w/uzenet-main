"""Measure complete streaming playback and compare live SPI frames to packets."""
import hashlib,json,os,shutil,socket,subprocess,time
from pathlib import Path
import numpy as np
from PIL import Image
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=R/os.environ.get('FMV_OUT','build/fmv');D=O/'test';D.mkdir(exist_ok=True)
shutil.copy2(O/'FMV.uze',D/'FMV.uze');data=(O/'FMV.DAT').read_bytes()
sym={a[-1]:int(a[0],16) for l in (O/'FMV.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
api=proc=None;report=dict(passed=False);samples=[]
try:
 proc=subprocess.Popen([str(R/'build/audio-fifo/cuzebox.exe'),str(D/'FMV.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 api.command('LOAD_ROM WAIT '+(D/'FMV.uze').as_posix())
 api.command(f'RUN_TO {sym["fmv_started"]//2}');api.wait()
 startup_cycles=api.command('READ_REGS')['cycle'];print('Startup',startup_cycles/28636360,flush=True)
 assert read('fmv_loaded',2)==4 and read('walk_ready'),(read('fmv_loaded',2),read('walk_ready'),read('walk_error'))
 guard=sym['__bss_end'];api.command(f'WRITE_MEM SRAM {guard&4095} '+' '.join(['165']*128))
 for step in range(56):
  if step==20 and os.environ.get('FMV_STALL'):
   assert read('fmv_loaded',2)-read('fmv_shown',2)>40
   # Use the absolute kernel clock, not the relative movie clock.
   until=(read('start_tick',2)+read('fmv_ticks',2)+120)&65535
   api.command(f'WRITE_MEM SRAM {sym["fmv_pause_until"]&4095} {until&255} {until>>8}')
  api.command('STEP_INTO');api.frames(60)
  row={n:read(n,k) for n,k in [('fmv_loaded',2),('fmv_shown',2),('fmv_ticks',2),('fmv_starved',2),('fmv_dropped',2),('fmv_audio_starved',1),('audio_music_underruns',1),('walk_missed',1),('walk_error',1),('fmv_done',1),('fmv_sd_retries',2)]}
  samples.append(row);print(row,flush=True)
  if row['walk_error']:break
  frame=row['fmv_shown'];base=0x10000+(frame%64)*10240
  raw=api.memory('SPIRAM',base,10240);expected=data[512+frame*10240:512+(frame+1)*10240]
  assert raw==expected,('frame RAM',frame)
  p=api.memory('SRAM',read('walk_scanstart',2),357)
  assert [int.from_bytes(p[y*3:y*3+3],'big') for y in range(118)]==[base+544+y*80 for y in range(118)]
  assert api.memory('SRAM',sym['walk_palette'],16)==raw[:16]
  if frame in (0,824) or len(samples)%5==0:
   a=np.frombuffer(raw[544:9984],np.uint8);pixels=np.stack((a>>4,a&15),axis=1).reshape(118,160)
   pal=np.frombuffer(raw[:16],np.uint8).astype(np.uint16);rgb=np.stack(((pal&7)*255//7,((pal>>3)&7)*255//7,(pal>>6)*85),axis=1).astype(np.uint8)
   Image.fromarray(rgb[pixels]).resize((480,354),Image.Resampling.NEAREST).save(O/f'frame-{frame:03}.png')
  if row['fmv_done']:break
 report.update(samples=samples,startup_seconds=startup_cycles/28636360,rom_sha256=hashlib.sha256((D/'FMV.uze').read_bytes()).hexdigest(),presentations=read('fmv_presentations',2),disk_bytes=read('fmv_disk_bytes',4),audio_bytes=read('fmv_audio_loaded',4))
 assert row['fmv_done']==1 and row['fmv_loaded']==825 and row['fmv_shown']==824,row
 assert not any(row[n] for n in ('fmv_starved','fmv_dropped','fmv_audio_starved','audio_music_underruns','walk_missed','walk_error')),row
 assert read('fmv_presentations',2)==825
 assert api.memory('SRAM',guard,128)==bytes([165])*128
 report.update(passed=True,stack_guard_bytes=128,render_lines=read('render_lines_count'))
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 report['injected_producer_pause_fields']=120 if os.environ.get('FMV_STALL') else 0
 config.unlink(missing_ok=True);(O/('stall-checks.json' if os.environ.get('FMV_STALL') else 'checks.json')).write_text(json.dumps(report,indent=2))
print({k:v for k,v in report.items() if k!='samples'})
