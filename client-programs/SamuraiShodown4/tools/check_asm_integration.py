"""Run compositor integration checks serially to bound emulator/host memory."""
import subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
for name in ('frontend','projectiles','adaptive_video','announcement_performance'):
 print('Checking '+name,flush=True)
 with (O/('asm-'+name+'.log')).open('w') as log:
  result=subprocess.run([sys.executable,str(R/'tools'/('check_'+name+'.py'))],cwd=R,stdout=log,stderr=subprocess.STDOUT)
 if result.returncode:
  print((O/('asm-'+name+'.log')).read_text(),flush=True)
  raise SystemExit(result.returncode)
 print('Passed '+name,flush=True)
