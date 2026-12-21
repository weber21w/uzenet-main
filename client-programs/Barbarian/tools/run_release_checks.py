"""Run independent source/asset checks; save every failure for release triage."""
from pathlib import Path
import concurrent.futures,json,subprocess,sys,time
R=Path(__file__).resolve().parents[1];O=R/'build/release-audit-20261029';O.mkdir(exist_ok=True)
tests=[('logic',['check_logic.py','--spi']),('movement',['check_movement.py']),
 ('round-reset',['check_round_reset.py']),('ending',['check_ending.py']),
 ('head-flight',['check_head_flight.py']),('head-football',['check_head_football.py']),
 ('startup-defaults',['check_startup_defaults.py']),('pause-asm',['check_pause_asm.py']),
 ('pause-snapshot',['check_pause_snapshot.py']),('pause-redraw',['check_pause_redraw.py']),
 ('network',['check_network.py']),
 ('enemy-colors',['check_enemy_colors.py']),('scaling',['check_scaling.py']),
 ('blades',['check_blades.py']),('blood',['check_blood.py']),
 ('sfx-filters',['check_sfx_filters.py']),('audio-controls',['check_release_audio_controls.py'])]
def run(item):
 name,args=item;start=time.monotonic()
 with (O/(name+'.log')).open('w') as log:
  result=subprocess.run([sys.executable,str(R/'tests'/args[0]),*args[1:]],cwd=R,stdout=log,stderr=subprocess.STDOUT)
 row=dict(name=name,passed=result.returncode==0,exit_code=result.returncode,seconds=round(time.monotonic()-start,2))
 print(json.dumps(row),flush=True);return row
with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:results=list(pool.map(run,tests))
(O/'source-checks.json').write_text(json.dumps(dict(checks=results,all_passed=all(r['passed'] for r in results)),indent=2)+'\n')
