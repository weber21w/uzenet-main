"""Boot with the user's emulator settings, without altering their configuration."""
import json,shutil,socket,subprocess,time,sys
from check_emulator import Api,ROOT,OUT

def main():
 listening='--listen' in sys.argv
 d=ROOT/('build/startup-listen-check' if listening else 'build/startup-check');d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','*.hex','GAUNT128.UZE','LVL*.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','FRNT*.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 config=(OUT/'config.cfg').read_text()
 if listening:
  with socket.socket() as s:s.bind(('127.0.0.1',0));cable=s.getsockname()[1]
  config+=f'\nSerialRoute="5"\nTcpSerialMode="1"\nTcpSerialPort="{cable}"\n'
 (d/'config.cfg').write_text(config+f'\nApiServer=1\nApiServerPort={port}\nAudioMasterVolume=0\nFrameRateLimiter=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(d/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None;report={}
 try:
  end=time.monotonic()+20
  while api is None:
   try:api=Api(port,skip_frontend=False)
   except OSError:
    if time.monotonic()>end:raise
    time.sleep(.1)
  syms={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',syms[n]&4095,z),'little')
  api.command(f'RUN_TO {syms["gauntlet_frontend_ready"]//2}');api.wait()
  assert read('gauntlet_frontend')==1 and read('render_lines_count')==224
  for mask,next_label in ((8,'gauntlet_frontend_ready'),(256,'gauntlet_frontend_ready'),(256,'gauntlet_frame_ready')):
   api.command(f'SET_INPUT 0 {mask} 5');api.frames(8)
   api.command('SET_INPUT 0 0 5');api.frames(8)
   api.command(f'RUN_TO {syms[next_label]//2}');api.wait()
  for batch in range(10):
   api.frames(600)
   print('startup',batch,read('gauntlet_ready'),read('s240_error'),read('gauntlet_spi_banks'),flush=True)
   if read('gauntlet_ready') or read('s240_error'):break
  report={n:read(n,2 if n=='monster_tick' else 1) for n in ('gauntlet_ready','s240_error','gauntlet_spi_banks','link_state','link_error','player_count','s240_enabled','render_lines_count','s240_missed','monster_tick')}
  report['cpu']=api.command('READ_REGS');report['sd']=api.command('SD_STATUS');report['sd_trace']=api.command('SD_TRACE');print(json.dumps(report),flush=True)
  api.screenshot(d/'startup.png')
  assert report['gauntlet_ready']==1 and report['s240_error']==0 and report['player_count']==1 and report['link_state']==0,report
  initial=read('monster_tick',2);api.frames(180)
  report['solo_updates_180_frames']=(read('monster_tick',2)-initial)&65535
  assert report['solo_updates_180_frames']>=179
  assert read('link_state')==0 and read('player_count')==1
  report['advertising_without_peer']=listening
  report['controller_driven_menu_start']=True
  report['serial']=api.command('SERIAL_STATUS')
  if listening:
   assert report['serial']['tcp_diag']['avr_to_backend']>0,'No discovery advertisements sent'
   assert report['serial']['tcp_diag']['backend_to_avr']==0,'Unexpected peer in isolated test'
  report['passed']=True
 finally:
  (d/'report.json').write_text(json.dumps(report,indent=2))
  if api:api.close()
  proc.terminate();proc.wait();log.close()
if __name__=='__main__':main()
