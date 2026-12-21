"""Reproduce held fire through the live AVR update, with valid actor indices."""
import json, socket, struct, subprocess, time, shutil, sys
import check_emulator as em
from native_actor_fixture import rebuild_actor_index, write_spi
ROOT=em.ROOT; LIVE=ROOT/'default'; OUT=ROOT/'build/fire-overlap/live'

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
  off={'LEVEL_ACTORS':96064,'LEVEL_OBJECT_KIND':15808,'LEVEL_NES_RAM':97088}
  for kind in (tuple(map(int,sys.argv[1:])) or (18,19,20,22,26)):
   for hero in (0,1,2,3):
    api.command('LOAD_ROM WAIT '+(OUT/'GAUNT128.UZE').as_posix());run('MonstersTick')
    for address,size in ((88384,3840),(92224,3840),(11840,3840),(96064,1024),(15808,128)):
     write_spi(api,address,bytes(size))
    write_spi(api,96064+20*8,struct.pack('<6BH',12,12,kind,0,3,1,250))
    write_spi(api,15808+20,bytes([kind]))
    rebuild_actor_index(api,off)
    for name,value,size in (('player_px',96,2),('player_py',96,2),('player_health',1000,2),('player_count',1,1),('player_enabled',1,1),('player_class',hero,1),('player_upgrades',0,1),('player_direction',0,1),('player_attack',0,1),('player_transition',0,1),('player_exit',0,1),('exit_next',0,1),('monster_active',1,1),('nes_cache_prefix',64,1)):
     put(name,value,size)
    api.command('SET_INPUT 0 256 1000')
    # Paused at MonstersTick entry: its first controller read already happened.
    # Seed that ABI argument too, so the ghost cannot absorb before held fire.
    api.command('WRITE_REG R24 0');api.command('WRITE_REG R25 1')
    run('gauntlet_frame_ready');trace=[]
    for t in range(12):
     step()
     trace.append(dict(t=t,actor=list(api.memory('SPIRAM',96064+20*8,8)),shot=list(struct.unpack('<HHBB',api.memory('SRAM',sym['shots'],6))),work=read('interaction_work'),firing=read('player_firing'),attack=read('player_attack')))
    assert trace[-1]['actor'][2]==0,('held fire failed to kill overlapping enemy',kind,hero,trace)
    rows.append(dict(kind=kind,hero=hero,trace=trace))
    print(kind,hero,[(r['actor'][2:5:2],r['shot'][3],r['work'],r['firing']) for r in trace],flush=True)
  name='report'+('-'+'-'.join(sys.argv[1:]) if sys.argv[1:] else '')+'.json'
  (OUT/name).write_text(json.dumps(rows,indent=2)+'\n')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
