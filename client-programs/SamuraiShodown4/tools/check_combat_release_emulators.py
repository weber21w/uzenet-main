"""Serial emulator release checks. Never relink while this script is running."""
import os,sys,subprocess,time
from pathlib import Path
r=Path(__file__).resolve().parents[1];o=r/'build/audio-fifo'
checks=[('intro',{}),('banner_scroll',{}),('alpha_counters_avr',{}),('combat_feedback_avr',{}),('projectiles',{}),('adaptive_video',{}),('frontend',{}),('menus',{}),('staged_loading',{}),('result_audio',{}),('expanded_performance',{'SFA2_PERF_IDS':'0,12'}),('expanded_performance',{'SFA2_PERF_IDS':'0,12','SFA2_PERF_DUAL':'1','SFA2_PERF_REPORT':'dual-performance-checks.json'})]
with (o/'combat-emulator-validation.log').open('w') as log:
 for name,extra in checks:
  label=name+(' dual' if extra.get('SFA2_PERF_DUAL') else '');print('RUN',label,flush=True);start=time.monotonic()
  p=subprocess.run([sys.executable,f'tools/check_{name}.py'],cwd=r,env={**os.environ,**extra},stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
  log.write(label+'\n'+p.stdout+'\n');log.flush()
  if p.returncode:print(p.stdout,flush=True);p.check_returncode()
  print('PASS',label,round(time.monotonic()-start,1),'seconds',flush=True)
