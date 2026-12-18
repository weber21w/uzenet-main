"""Regression: lethal knockdown transitions must reset the shorter dizzy cycle."""
import hashlib,json,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';RUN=O/'boss-results-test';RUN.mkdir(exist_ok=True)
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
 run('mk_front_ready');write('mk_game_mode',[1]);write('mk_unlocked',[1]);write('mk_fighter',[2,8]);write('mk_front_state',[4]);run('mk_presented');api.fight_ready(sym)
 for boss in (7,8):
  for winner in (0,1):
   for hurt in (0,1,35):
    write('mk_roster',[2,boss]);write('mk_fighter',[2,0 if boss==8 else 1]);write('mk_morph',[0,0]);write('mk_round_state',[0]);write('mk_match_done',[0]);write('mk_round_wins',[1,1]);write('mk_round_tick',[0,0]);write('mk_round_winner',[255]);write('mk_timer',[99]);write('mk_x',[16,96])
    damage=[100,100];damage[winner]=hurt;write('mk_damage',list(b''.join(v.to_bytes(2,'little') for v in damage)))
    for n in ['mk_action','mk_action_tick','mk_stance','mk_jump_height','mk_launch_height','mk_ending_done','mk_ending_step','mk_ending_tick','mk_projectile','mk_blood_age']:write(n,[0,0])
    run('mk_simulated')
    if winner==0:assert num('mk_round_state')==1,('boss finish window',boss,hurt,num('mk_round_state'))
    else:
     assert num('mk_round_state')==5
     write('mk_round_tick',[239,0]);run('mk_simulated')
    for _ in range(240):
     run('mk_simulated')
     if num('mk_round_state')==2:break
    assert num('mk_round_state')==2
    assert num('mk_flawless')==int(hurt==0),(boss,winner,hurt,num('mk_flawless'))
    for _ in range(12):run('mk_presented')
    assert num('mk_banner_shown')==(11 if winner==0 else 17+boss-7),(boss,winner,hurt,num('mk_banner_shown'))
    report['cases'].append([boss,winner,hurt,num('mk_flawless')]);print(report['cases'][-1],flush=True)
    write('mk_round_tick',[119,0]);write('mk_ending_done',[1,1]);write('spiram_adpcm_sfx_active',[0,0]);write('queued_name',[255]);write('mk_sfx',[255]);run('mk_simulated')
    assert num('mk_round_state')==(6 if hurt==0 else 7),(boss,winner,hurt,num('mk_round_state'))
    assert num('walk_error')==num('walk_missed')==num('mk_audio_underflows')==0
 write('mk_game_mode',[0]);write('mk_ladder_match',[11]);write('mk_round_winner',[0]);write('mk_match_done',[1]);write('mk_load_pixel',[37]);run('mk_campaign_complete')
 assert num('mk_front_state')==6 and num('mk_load_pixel')==37
 api.frames(120);assert num('mk_front_state')==6
 api.screenshot(O/'campaign-complete-emulator.png')
 api.command('SET_INPUT 0 8 8');run('mk_front_ready');assert num('mk_front_state')==1
 report.update(passed=True,boss_finish_suppressed=True,flawless_only_unhurt=True,campaign_completion=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'boss-results-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
