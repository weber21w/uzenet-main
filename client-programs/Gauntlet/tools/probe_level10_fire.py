"""Reproduce held fire through the live AVR update, with valid actor indices."""
import json, socket, struct, subprocess, time, shutil, sys
import check_emulator as em
from native_actor_fixture import rebuild_actor_index, write_spi
ROOT=em.ROOT; LIVE=ROOT/'default'; OUT=ROOT/'build/fire-overlap/level10'

def main():
 OUT.mkdir(parents=True,exist_ok=True)
 for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(LIVE/name,OUT/name)
 em.OUT=OUT
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (OUT/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(OUT/'emulator.log').open('w');proc=subprocess.Popen([str(LIVE/'cuzebox.exe'),str(OUT/'GAUNT128.UZE')],cwd=OUT,startupinfo=startup,stdout=log,stderr=log)
 api=None;rows=[]
 try:
  for _ in range(200):
   try:api=em.Api(port);break
   except OSError:time.sleep(.1)
  assert api
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  def read(n,size=1):return int.from_bytes(api.memory('SRAM',sym[n],size),'little')
  def put(n,value,size=1):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,value.to_bytes(size,'little'))))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def step():api.command('STEP_INTO');run('gauntlet_frame_ready')
  api.command('LOAD_ROM WAIT '+(OUT/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
  put('gauntlet_level_request',9);step()
  assert read('gauntlet_level')==9
  put('player_px',137,2);put('player_py',417,2)
  for t in range(1200):
   buttons=256|((16,128,32,64)[(t//300)%4])
   api.command(f'SET_INPUT 0 {buttons} 1000');step()
   actors=api.memory('SPIRAM',96064,1024)
   px,py=read('player_px',2),read('player_py',2)
   near=[(i,*actors[i*8:i*8+8]) for i in range(128) if actors[i*8+2]==18 and abs(actors[i*8]*8-px)<16 and abs(actors[i*8+1]*8-py)<16]
   row=dict(t=t,x=px,y=py,shot=list(struct.unpack('<HHBB',api.memory('SRAM',sym['shots'],6))),work=read('interaction_work'),firing=read('player_firing'),attack=read('player_attack'),near=near)
   rows.append(row)
   if t%50==0:print(row,flush=True)
   if near and t%50==0:
    api.screenshot(OUT/f'near-{t}.bmp')
    (OUT/f'near-{t}.spi').write_bytes(api.memory('SPIRAM',0,131072))
    (OUT/f'near-{t}.sram').write_bytes(api.memory('SRAM',0,4096))
  (OUT/'report.json').write_text(json.dumps(rows,indent=2)+'\n')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
