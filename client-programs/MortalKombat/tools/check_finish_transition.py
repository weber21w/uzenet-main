"""Regression: lethal knockdown transitions must reset the shorter dizzy cycle."""
import hashlib,json,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';RUN=O/'finish-transition-test';RUN.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
for src,dst in [(R/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe'),(O/'MORTALK1.UZE',RUN/'MORTALK1.UZE')]:copy_fixture(src,dst)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(RUN/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\n')
startup=startup_info()
api=None;proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest(),cases=[])
try:
 proc=subprocess.Popen([str(RUN/'cuzebox.exe'),str(RUN/'MORTALK1.UZE')],cwd=RUN,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def read(n,size=1):return api.memory('SRAM',sym[n]&4095,size)
 def num(n,size=1):return int.from_bytes(read(n,size),'little')
 def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 run('mk_front_ready');write('mk_game_mode',[1]);write('mk_front_state',[4]);run('mk_presented');api.fight_ready(sym);api.fixture_roster()
 for f in range(7):
  for move,key in [('uppercut',34),('sweep',320)]:
   for p in range(2):api.command(f'CLEAR_INPUT {p}')
   write('mk_game_mode',[1]);write('cpu_plan',[0]);write('cpu_guard',[0]);write('cpu_tick',[0]);
   write('mk_fighter',[f,f]);write('mk_round_state',[0]);write('mk_round_wins',[1,0]);write('mk_round_tick',[0,0]);write('mk_round_winner',[255]);write('mk_damage',[0,0,99,0]);write('mk_x',[40,70] if move=='sweep' else [44,68]);write('mk_timer',[99])
   for n in ['mk_action','mk_action_tick','mk_stance','mk_movement_done','mk_launch_height','launch_velocity','mk_jump_height','mk_ending_done','mk_hit_latched','mk_guard_stun','mk_projectile','mk_ending_tick']:
    write(n,[0,0])
   # A prior knockdown can leave an index beyond the four-step dizzy table.
   write('mk_ending_step',[0,21]);write('previous',[0,0,0,0])
   api.command(f'SET_INPUT 0 {key} 100')
   pending=False;peak=0
   for _ in range(240):
    run('mk_simulated')
    if num('mk_round_state')==11:
     if not pending and move=='uppercut':assert read('mk_action',2)[0]==5
     pending=True;peak=max(peak,read('mk_launch_height',2)[1])
    if num('mk_round_state')==5:break
   assert pending,('missing knockdown before finish',f,move)
   if move=='uppercut':assert peak>=40,('uppercut launch cancelled',f,peak)
   assert num('mk_round_state')==5 and num('mk_round_tick',2)==0,(f,move,num('mk_round_state'))
   assert read('mk_launch_height',2)[1]==0
   api.command('CLEAR_INPUT 0');run('mk_simulated')
   # Activate the defeated CPU after contact so fixture setup cannot be interrupted.
   if move=='uppercut':write('mk_game_mode',[0])
   for _ in range(12):
    run('mk_presented')
    assert num('mk_round_state')==5 and num('mk_round_winner')==0,(f,move,num('mk_round_state'),num('mk_round_tick',2),list(read('mk_action',2)),num('mk_fatality'))
    assert read('mk_ending_step',2)[1]<4,(f,move,list(read('mk_ending_step',2)))
    assert num('mk_front_state')==4 and num('walk_error')==0 and num('walk_missed')==0
    assert num('mk_audio_underflows')==0
   api.command('CLEAR_INPUT 0');api.command('SET_INPUT 0 1024 8');api.frames(3);run('mk_simulated')
   assert num('finish_ready')==1,'Block-held fatality input must remain available after releasing punch'
   api.command('CLEAR_INPUT 0')
   while num('mk_round_tick',2)<239:
    run('mk_simulated')
    assert num('mk_round_state')==5,('finish window ended early',f,move,num('mk_round_tick',2))
   run('mk_simulated');assert num('mk_round_state')==1
   report['cases'].append([f,move]);print(f,move,flush=True)
 report.update(passed=True,held_lethal_attack_preserves_finish=True,full_finish_fields=240,single_player_uppercuts=True,block_held_handoff=True,lethal_launch_completed=True,full_finish_after_landing=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'finish-transition-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
