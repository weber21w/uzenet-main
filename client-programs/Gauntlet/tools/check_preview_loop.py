"""Exercise the real loop with delayed and then confirmed remote input."""
import json,socket,subprocess,time,shutil,struct,hashlib
from pathlib import Path
import check_emulator as em
ROOT=em.ROOT;LIVE=ROOT/'default'
def main():
 folder=ROOT/'build/local-preview/loop';folder.mkdir(parents=True,exist_ok=True)
 for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(LIVE/name,folder/name)
 with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
 (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nResidentBootloader=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(folder/'emulator.log').open('w');proc=subprocess.Popen([str(LIVE/'cuzebox.exe'),str(folder/'GAUNT128.UZE')],cwd=folder,startupinfo=startup,stdout=log,stderr=log)
 api=None;report={'passed':False}
 try:
  em.OUT=folder
  for _ in range(200):
   try:api=em.Api(port);break
   except OSError:time.sleep(.1)
  assert api
  sym={v[2]:int(v[0],16) for line in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  def read(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name],n),'little')
  def put(name,value,n=1):api.command(f'WRITE_MEM SRAM {sym[name]&4095} '+' '.join(map(str,value.to_bytes(n,'little'))))
  def run(name,advance=False):
   if advance:api.command('STEP_INTO')
   api.command(f'RUN_TO {sym[name]//2}');api.wait()
  run('gauntlet_frame_ready');assert not read('s240_error')
  # Initialize the ordinary second player through its actual join path.
  api.command('SET_INPUT 1 8 100')
  for _ in range(3):
   run('gauntlet_frame_ready',True)
   if read('player_count')==2:break
  api.command('SET_INPUT 1 0 1000')
  assert read('player_count')==2
  for local_view in (0,1):
   put('view_player',local_view);put('link_state',3);put('input_latched',1);put('local_input',128,2);put('preview_confirm',read('vsync_counter',2),2)
   put('link_rx_head',0);put('rx_tail',0);put('used',0)
   now=read('vsync_counter',2);put('sent',now,2)
   api.command(f'WRITE_MEM SRAM {(sym["s240_workspace"]+7*256+93)&4095} {now&255} {now>>8}')
   api.command('SET_INPUT 0 128 1000')
   names={'player_px':2,'player_py':2,'player_health':2,'player_keys':1,'player_bombs':1,'player_treasure':2,'player_attack':1,'player_pose':1,'other':37,'monster_tick':2,'game_frame':2,'health_clock':1,'shots':12,'room_frames':2,'s240_x':2,'s240_y':2}
   def state():return {name:api.memory('SRAM',sym[name],n).hex() for name,n in names.items()}
   before=state();spi=api.memory('SPIRAM',0,131072)
   base=read('player_px',2) if not local_view else read('other',2)
   run('HeroSlots',True);regs=api.command('READ_REGS')['regs'];draw_x=(regs[24]|regs[25]<<8)&511
   # A pending right input plus live right input is visible before simulation.
   displacement=(draw_x-base)&511
   assert 0<displacement<=8,('no local preview',local_view,base,draw_x,read('vsync_counter',2),read('preview_confirm',2))
   run('gauntlet_frame_ready');after=state()
   assert before==after,('wait advanced gameplay',[(k,before[k],after[k]) for k in before if before[k]!=after[k]])
   assert api.memory('SPIRAM',0,131072)==spi,'wait rendering changed SPI gameplay state'
   report.setdefault('views',[]).append(dict(local_view=local_view,preview_pixels=displacement,game_state_unchanged=True,spi_unchanged=True))
   # Let the bounded preview expire: it must remain safe and never simulate.
   put('preview_confirm',(read('vsync_counter',2)-8)&65535,2)
   run('HeroSlots',True);regs=api.command('READ_REGS')['regs'];assert ((regs[24]|regs[25]<<8)&511)==base
   run('gauntlet_frame_ready');assert state()==before
   seq=read('link_frame',2);payload=bytearray(struct.pack('<BBHHH',167,71,seq,0,0));crc=65535
   for byte in payload:
    crc^=byte
    for _ in range(8):crc=(crc>>1)^((0xa001) if crc&1 else 0)
   payload+=struct.pack('<H',crc)
   api.command(f'WRITE_MEM SRAM {sym["link_rx"]&4095} '+' '.join(map(str,payload)))
   put('used',0);put('rx_tail',0);put('link_rx_head',10)
   tick=read('monster_tick',2);run('gauntlet_frame_ready',True)
   assert read('link_frame',2)==((seq+1)&65535) and read('monster_tick',2)==((tick+1)&65535),'confirmation did not advance exactly once'
  report.update(passed=True,late_packet_advances_once=True,stale_preview_returns_to_confirmed=True,flash=json.loads((LIVE/'memory.json').read_text())['flash'])
 except Exception as exc:report['error']=repr(exc);raise
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close();(folder/'report.json').write_text(json.dumps(report,indent=2)+'\n')
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()
