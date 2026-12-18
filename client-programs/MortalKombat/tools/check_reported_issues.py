"""Regression: independent versus controls, AI morphs, and clean boss completion."""
import hashlib,json,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';RUN=O/'reported-issues-test';RUN.mkdir(exist_ok=True)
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
 run('mk_front_ready');write('mk_title_choice',[1]);api.command('SET_INPUT 0 8 4');api.frames(48)
 def step_input(player,key):
  api.command('CLEAR_INPUT 0');api.command('CLEAR_INPUT 1');api.frames(4)
  api.command(f'SET_INPUT {player} {key} 4');api.frames(8)
 assert num('mk_game_mode')==1 and num('mk_front_state')==2
 before=read('mk_fighter',2)
 api.command('SET_INPUT 0 128 4');api.command('SET_INPUT 1 64 4');api.frames(8)
 assert all(a!=b for a,b in zip(before,read('mk_fighter',2))),('simultaneous movement',before,read('mk_fighter',2))
 step_input(1,8);assert num('mk_select_ready')==2 and num('mk_front_state')==3
 before=read('mk_fighter',2);step_input(0,128)
 assert read('mk_fighter',2)[0]!=before[0] and read('mk_fighter',2)[1]==before[1]
 step_input(1,128);assert read('mk_fighter',2)[1]==before[1]
 # Cancel P2, then confirm P1 twice: P2 must remain unconfirmed.
 step_input(1,1);assert num('mk_select_ready')==0
 step_input(0,8);assert num('mk_select_ready')==1
 step_input(0,8);assert num('mk_select_ready')==1 and num('mk_front_state')==3
 # Load all resident morph artwork for the next checks.
 write('mk_unlocked',[1]);write('mk_fighter',[2,8]);api.command('SET_INPUT 1 8 4');run('mk_presented');api.fight_ready(sym)
 assert num('mk_load_fighters')==255
 report['simultaneous_selection_and_independent_confirmation']=True
 for winner in (0,1):
  write('mk_game_mode',[1]);write('mk_round_winner',[winner]);write('mk_match_done',[1]);write('mk_load_pixel',[37]);run('mk_continue_ready')
  step_input(winner,8);assert num('mk_front_state')==5,('winner accepted loser continue',winner)
  api.command('CLEAR_INPUT 0');api.command('CLEAR_INPUT 1');api.frames(4)
  api.command(f'SET_INPUT {1-winner} 8 4');run('mk_presented');api.fight_ready(sym)
  assert num('mk_load_pixel')==37
 report['loser_only_continue_both_players']=True
 # Exercise autonomous morph and return, without a controller combination.
 write('mk_game_mode',[0]);write('mk_round_state',[0]);write('mk_action',[0,0]);write('mk_stance',[0,0]);write('mk_damage',[0]*4)
 write('cpu_morph',[0]);write('cpu_random',[73]);write('mk_morph',[0,0]);write('mk_fighter',[2,0]);write('mk_roster',[2,8])
 run('mk_simulated');assert read('mk_morph',2)[1]==1 and read('mk_fighter',2)[1]==(73*17+43)%256%7
 write('mk_action',[0,0]);write('mk_stance',[0,0]);write('cpu_morph',[0]);run('mk_simulated')
 assert read('mk_morph',2)[1]==0 and read('mk_fighter',2)[1]==0
 report['cpu_morph_and_return_no_load']=True
 # The last boss pose must survive every result phase, including morph KO.
 write('mk_game_mode',[1]);write('mk_morph',[0,1]);write('mk_damage',[0,0,100,0]);write('mk_round_winner',[0]);write('mk_round_wins',[1,1]);write('mk_action',[0,0]);write('mk_action_tick',[0,0])
 stamps=[]
 for state in (2,6,7):
  write('mk_round_state',[state]);write('mk_round_tick',[0,0]);write('mk_match_done',[0]);run('mk_simulated');run('mk_presented')
  assert read('mk_morph',2)[1]==0
  stamps.append(read('draw_stamp',60)[50:60])
 assert len(set(stamps))==1,('boss final pose changed',stamps)
 write('mk_game_mode',[0]);write('mk_ladder_match',[11]);write('mk_match_done',[1]);run('mk_campaign_complete')
 assert num('mk_banner_shown')==0
 api.frames(2);api.screenshot(O/'campaign-clean-result.png')
 report.update(passed=True,boss_stays_down=True,completion_has_no_departing_banner=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'reported-issues-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))

