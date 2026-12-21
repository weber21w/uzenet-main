"""Check shared GUI transfers at their real title-loader call sites."""
from pathlib import Path
import json,os,shutil,socket,subprocess,time
from check_emulator import Api,ROOT,OUT

def main():
 d=ROOT/'build/flash-target/gui';d.mkdir(parents=True,exist_ok=True)
 shutil.copy2(OUT/'GAUNT128.UZE',d/'GAUNT128.UZE')
 for p in OUT.glob('*.DAT'):
  target=d/p.name
  if target.exists() and not os.path.samefile(p,target):target.unlink()
  if not target.exists():os.link(p,target)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w')
 proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None
 try:
  deadline=time.monotonic()+20
  while api is None:
   try:api=Api(port,skip_frontend=False)
   except OSError:
    if time.monotonic()>deadline:raise
    time.sleep(.1)
  sym={a[2]:int(a[0],16) for l in (OUT/'Gauntlet.sym').read_text().splitlines() if len(a:=l.split())==3}
  def run(pc):api.command(f'RUN_TO {pc}');api.wait()
  def enter(name):
   run(sym[name]//2);r=api.command('READ_REGS')
   return r['regs'],int.from_bytes(api.memory('SRAM',r['sp']+1,2),'big')
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix())
  for _ in range(4):
   r,ret=enter('GuiWriteTile');a=r[24]|r[25]<<8;src=r[22]|r[23]<<8
   tile=api.memory('SRAM',src,16)
   before=api.memory('SPIRAM',a,8*62)
   want=bytearray(before)
   for y in range(8):want[y*62:y*62+2]=tile[y*2:y*2+2]
   run(ret);assert api.memory('SPIRAM',a,8*62)==want
  r,ret=enter('GuiReadTiles');a=int.from_bytes(bytes(r[22:26]),'little')
  raw=api.memory('SPIRAM',a,1024);before=api.memory('SRAM',sym['s240_cache'],2048)
  want=bytearray(before)
  for y in range(8):want[y*256:y*256+128]=raw[y*128:y*128+128]
  run(ret);assert api.memory('SRAM',sym['s240_cache'],2048)==want
  r,ret=enter('GuiReadMap');a=r[24]|r[25]<<8
  raw=api.memory('SPIRAM',a,28*31);rows=api.memory('FLASH',sym['s240_map_rows'],56)
  run(ret)
  for y in range(28):
   dst=int.from_bytes(rows[y*2:y*2+2],'little')
   assert api.memory('SRAM',dst,31)==raw[y*31:y*31+31]
  run(sym['gauntlet_frontend_ready']//2)
  assert api.memory('SRAM',sym['s240_error'],1)==bytes([0])
  report=dict(passed=True,tile_writes=4,cached_rows=8,descriptor_rows=28,title_loaded=True)
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()

if __name__=='__main__':main()
