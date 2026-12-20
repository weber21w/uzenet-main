"""Ensure unavailable/corrupt music cannot start an invalid SPI stream."""
import os,sys,socket,subprocess,time,json
from pathlib import Path
r=Path(__file__).resolve().parents[1];s=r.parents[2]/'uzebox-master/demos/SFA2'
sys.path.insert(0,str(s/'tools'));from emulator_api import Api
sy={v[-1]:int(v[0],16) for line in subprocess.check_output(['avr-nm',str(r/'default/ColumnsNet.elf')],text=True).splitlines() if len(v:=line.split())==3}
d=r/'default/music-test';results=[]
for case in ('corrupt','truncated','misnamed'):
 run=d/case;run.mkdir(exist_ok=True)
 blob=bytearray((r/'default/COLUNET.UZE').read_bytes())
 if case=='corrupt':blob[-1]^=1
 if case=='truncated':blob=blob[:61952+128]
 rom=run/('WRONG.UZE' if case=='misnamed' else 'COLUNET.UZE');rom.write_bytes(blob)
 with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
 (run/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\n')
 with (run/'emulator.log').open('w') as log:
  p=subprocess.Popen([str(s/'build/network-stack/emulator/cuzebox'),str(rom)],cwd=run,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log)
  try:
   for _ in range(100):
    try:a=Api(port);break
    except OSError:assert p.poll() is None;time.sleep(.1)
   a.command('LOAD_ROM WAIT '+str(rom));a.command(f'RUN_TO {sy["DoTitle"]//2}');a.wait()
   assert a.memory('SRAM',sy['music_flags'],1)==bytes(1),case
   assert a.memory('SRAM',sy['playSong'],1)==bytes(1),case
   a.frames(60);a.close();results.append(dict(case=case,title_reached=True,music_disabled=True));print(results[-1],flush=True)
  finally:p.terminate();p.wait()
(d/'faults.json').write_text(json.dumps(results,indent=2)+'\n')
