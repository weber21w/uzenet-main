"""AVR integration: result calls finish before round/ladder transitions."""
import hashlib,json,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'result-audio-test';D.mkdir(exist_ok=True)
shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
meta=json.loads((O/'assets.json').read_text());clips={c['id']:c for c in meta['audio_sfx_clips']};base=meta['announcer_base']
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
api=proc=None;report=dict(passed=False);cases=[]
try:
 proc=subprocess.Popen([str(O/'cuzebox.exe'),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api;api.combat_boot(sym)
 def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 def run(label='walk_presented'):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
 for case in ('human_win_busy','cpu_match_win','draw','versus_p2_win'):
  if cases:api.command('LOAD_ROM WAIT '+(D/'SFA2.uze').as_posix())
  run();run();api.frames(300);run()
  # Start from settled combat; trigger the real timer decision with one tick left.
  assert not read('game_prefight',2)
  run('GameTickPair');write('game_campaign',[1]);write('game_mode',[int(case=='versus_p2_win')])
  hp=(144,80) if case=='human_win_busy' else (80,144) if case!='draw' else (144,144)
  api.command(f'WRITE_MEM SRAM {(sym["game"]+5)&4095} {hp[0]}')
  api.command(f'WRITE_MEM SRAM {(sym["game"]+15)&4095} {hp[1]}')
  if case=='cpu_match_win':api.command(f'WRITE_MEM SRAM {(sym["game"]+19)&4095} 1')
  if case=='human_win_busy':
   write('audio_sfx_request',[base+9])
   for _ in range(180):
    run()
    if read('audio_sfx_last')==base+9:break
   assert read('audio_sfx_last')==base+9,('busy fixture',read('audio_sfx_last'),read('audio_sfx_request'))
  start=api.command('READ_REGS')['cycle'];before=read('audio_effects',2)
  write('game_seconds',[1]);write('round_subsecond',[1]);seen=[];completed=[];previous=None;held=False;began=0;triggered=False
  def complete(now):
   if previous>=base:assert now-began>=clips[previous]['seconds']*.97,(case,'truncated duration',previous,now-began)
   completed.append(previous)
  for _ in range(600):
   run()
   elapsed=(api.command('READ_REGS')['cycle']-start)/28636360
   current=read('audio_sfx_current');playing=read('announcer_playing') and read('spiram_adpcm_sfx_active')
   if previous is not None and (not playing or current!=previous):
    complete(elapsed);previous=None
   if playing and previous is None:
    assert base<=current<=base+9
    seen.append(current);previous=current;began=elapsed
   if not read('game_seconds'):triggered=True
   if elapsed>3.1 and read('game_seconds')==0:held=True
   if triggered and (read('game_seconds') or read('game_menu')):break
  expected=[base+6,base+8 if case=='draw' else base+9 if case=='cpu_match_win' else base+7]
  assert [n for n in seen if n>=base+6]==expected,(case,seen)
  assert all(n in completed for n in expected),(case,'result truncated',seen,completed)
  assert read('game_seconds') or read('game_menu'),('result did not release',case)
  if case=='human_win_busy':assert held,'Busy sound did not exercise the end-of-round hold'
  for n in ('audio_music_underruns','audio_sfx_underruns','walk_missed'):assert not read(n,2 if n=='audio_sfx_underruns' else 1),(case,n,read(n,2))
  cases.append(dict(case=case,calls=seen,completed=completed,transition_seconds=round(elapsed,3),extended_result_hold=held))
  print(cases[-1],flush=True)
 report.update(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),cases=cases)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'result-audio-checks.json').write_text(json.dumps(report,indent=2))
print(report)
