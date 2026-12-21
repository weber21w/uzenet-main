"""Fixed-camera seam proof; build with GAUNTLET_WRAP_PROBE and BUFFERED_RASTER.
Checks 128 mixed background/RAM views (5,898,240 pixels). Not normal gameplay.
"""
import json,socket,subprocess,shutil,time
from check_emulator import Api,ROOT,OUT
d=ROOT/'build/scanline-investigation';d.mkdir(exist_ok=True)
for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL000.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT'):
 for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(d/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log);api=None
try:
 for _ in range(100):
  try:api=Api(port);break
  except OSError:time.sleep(.1)
 assert api
 sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
 assert 's240_wrap_pair_dispatch_64' in sym, 'Build the fixed-camera seam probe first'
 def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait();return api.command('READ_REGS')['cycle']
 def write(n,v,z=1):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v.to_bytes(z,'little'))))
 run('gauntlet_frame_ready');write('player_enabled',0);write('s240_x',0,2);write('s240_y',0,2)
 api.command('STEP_INTO');run('gauntlet_frame_ready')
 expected=(OUT/'expected.dac').read_bytes();report={'passed':False,'views':[]}
 from PIL import Image
 for case in range(128):
  mask=case//4
  x0=496+case%4;write('s240_x',x0,2);write('s240_y',239,2);write('monster_paused',2)
  write('cached_x',255)
  api.command('STEP_INTO');run('gauntlet_frame_ready')
  rows=[int.from_bytes(api.memory('FLASH',sym['s240_map_rows']+i*2,2),'little') for i in range(25)]
  for row in rows:
   for col in range(5):
    if mask&(1<<col):api.command(f'WRITE_MEM SRAM {row+col} 96')
  for r in range(8):api.command(f"WRITE_MEM SRAM {(sym['s240_cache']&65535)+r*256} 0 0 0 0")
  api.command(f"WRITE_MEM SRAM {sym['s240_pair_lut']&65535} 255 255")
  api.frames(3)
  path=d/f'wrap-ram-{mask}.bmp';api.screenshot(path);raw=Image.open(path).convert('RGB');bad=[]
  for y in range(192):
   for x in range(240):
    c=expected[(y+239)*512+((x+x0)&511)]
    if (x+x0%8)//8<5 and mask&(1<<((x+x0%8)//8)):c=255
    want=((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85)
    actual=raw.getpixel((8+int(((x+.5)*6-2)*624/1440),37+y))
    if actual!=want:bad.append((x,y))
  report['views'].append({'x':x0,'mask':mask,'bad':len(bad),'first_bad':bad[:20]});print(report['views'][-1],flush=True)
 report['passed']=all(not v['bad'] for v in report['views'])
 (d/'wrap-probe-ram.json').write_text(json.dumps(report,indent=2));assert report['passed'],report
finally:
 if api:api.close()
 proc.terminate();proc.wait();log.close()

