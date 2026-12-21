"""Capture the one-line bar and verify SRAM text-row HSYNC timing."""
from pathlib import Path
import json,shutil,socket,struct,subprocess,time,zlib
from PIL import Image
import check_emulator as em
from check_emulator import Api,ROOT,OUT

def capture(error):
 folder=ROOT/'build/level-compression'/('error-ui' if error else 'loading-ui');folder.mkdir(exist_ok=True)
 for name in ['GAUNT128.UZE','Gauntlet.sym']:shutil.copy2(OUT/name,folder/name)
 em.OUT=folder;sym={v[2]:int(v[0],16) for l in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=l.split())==3}
 data=bytearray((folder/'GAUNT128.UZE').read_bytes())
 if error:struct.pack_into('<HH',data,512+sym['PackedLoad'],0x940c,sym['GameError']//2)
 else:struct.pack_into('<H',data,512+sym['LinkRebuildWorld'],0xcfff)
 size=struct.unpack_from('<I',data,8)[0];struct.pack_into('<I',data,334,zlib.crc32(data[512:512+size]));(folder/'GAUNT128.UZE').write_bytes(data)
 with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
 (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nResidentBootloader=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(folder/'emulator.log').open('w');proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(folder/'GAUNT128.UZE')],cwd=folder,startupinfo=startup,stdout=log,stderr=log);api=None
 try:
  for _ in range(200):
   try:api=Api(port);break
   except OSError:time.sleep(.1)
  assert api
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait();return api.command('READ_REGS')
  if error:run('gauntlet_error_ready');api.frames(3)
  else:run('LinkRebuildWorld');api.frames(3)
  assert api.memory('SRAM',sym['render_lines_count'],1)==bytes([8 if error else 1])
  assert api.memory('SRAM',sym['s240_enabled'],1)==b'\2'
  # Capture a whole uninterrupted field. Instruction/row stepping resets
  # CUzeBox's debugger video assembly and can leave only the last row.
  api.screenshot(folder/'screen.bmp')
  im=Image.open(folder/'screen.bmp').convert('RGB');im.save(folder/'screen.png')
  samples=[]
  for _ in range(8 if error else 3):
   reg=run('s240_error_line');samples.append(dict(cycle=reg['cycle'],rows=reg['regs'][8]))
   api.command('STEP_INTO')
  intervals=[(b['cycle']-a['cycle'])&0xffffffff for a,b in zip(samples,samples[1:])]
  if error:assert intervals==[1820]*7,intervals
  else:assert len(set(intervals))==1,intervals
  colors=im.getcolors(im.width*im.height);visible=[(c,n) for n,c in colors if max(c)>32]
  if not error:
   assert any(c[0]>150 and c[1]<50 and c[2]<50 for c,n in visible),visible
   assert any(min(c)>150 for c,n in visible),visible
   assert len({y for y in range(im.height) for x in range(im.width) if max(im.getpixel((x,y)))>32})==1
  return dict(error_screen=error,intervals=intervals,colors=visible,screenshot=str(folder/'screen.png'))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()

if __name__=='__main__':
 rows=[capture(False),capture(True)];r=dict(passed=True,rows=rows)
 (ROOT/'build/level-compression/ui.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
