"""Real AVR music cache, looping, tempo and ring-underflow checks."""
import os,sys,socket,subprocess,time,json
from pathlib import Path
r=Path(__file__).resolve().parents[1]
s=r.parents[2]/'uzebox-master/demos/SFA2'
sys.path.insert(0,str(s/'tools'))
from emulator_api import Api
symbols={v[-1]:int(v[0],16) for line in subprocess.check_output(['avr-nm',str(r/'default/ColumnsNet.elf')],text=True).splitlines() if len(v:=line.split())==3}
d=r/'default/music-test';d.mkdir(exist_ok=True)
rom=r/'default/COLUNET.UZE'
results=[]
for song in (0,1):
 for speed in (0,255):
  run=d/f'{song}-{speed}';run.mkdir(exist_ok=True)
  with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
  (run/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\n')
  with (run/'emulator.log').open('w') as log:
   p=subprocess.Popen([str(s/'build/network-stack/emulator/cuzebox'),str(rom)],cwd=run,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log)
   try:
    for _ in range(100):
     try:a=Api(port);break
     except OSError:assert p.poll() is None;time.sleep(.1)
    a.command('LOAD_ROM WAIT '+str(rom))
    a.command('STACK_PROBE CLEAR')
    a.command(f'RUN_TO {symbols["ColumnsMusicStart"]//2}');a.wait()
    assert a.memory('SRAM',symbols['music_flags'],1)[0]==1,'SD/SPI loading failed'
    assert a.memory('SPIRAM',0,6144)==(r/'data/columns_music.bin').read_bytes(),'SPI contents differ'
    a.command(f'WRITE_REG R24 {song}')
    a.command('STEP_INTO');a.wait()
    a.command(f'RUN_TO {symbols["DoTitle"]//2}');a.wait()
    a.command(f'WRITE_MEM SRAM {symbols["songSpeed"]&4095} {speed}')
    positions=[];track_states=set()
    for batch in range(36):
     a.frames(100)
     assert a.memory('SRAM',symbols['songStalls'],2)==bytes(2),('underflow',song,speed,batch)
     assert a.memory('SRAM',symbols['playSong'],1)[0],('stopped',song,speed,batch)
     positions.append(int.from_bytes(a.memory('SRAM',symbols['songPos'],2),'little'))
     track_states.add(a.memory('SRAM',symbols['tracks'],115))
    loops=sum(b<a for a,b in zip(positions,positions[1:]))
    assert loops>=1 and len(track_states)>10,(loops,len(track_states))
    stack=a.command('STACK_PROBE');gap=stack['minimum_sp']+1-(symbols['__bss_end']&65535)
    assert gap>0,gap
    result=dict(song=song,speed=speed,frames=3600,loops=loops,underflows=0,stack_gap=gap)
    results.append(result);print(result,flush=True);a.close()
   finally:p.terminate();p.wait()
(d/'results.json').write_text(json.dumps(results,indent=2)+'\n')
