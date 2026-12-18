"""Reproduce the fighter/stage capture corpus with recorded controller inputs."""
import subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
jobs=[['--start','1360','--end','2080','--every','2','--output','roster','--inputs','tools/roster-inputs.json'],
      ['--start','1360','--end','1880','--every','2','--output','roster-lower','--inputs','tools/lower-inputs.json'],
      ['--start','5700','--end','11701','--every','300','--output','attract-survey'],
      ['--start','5704','--end','5961','--every','1','--output','stage-animation'],
      ['--start','11700','--end','11957','--every','4','--output','courtyard-animation'],
      ['--start','8100','--end','8357','--every','4','--output','pit-animation']]
for args in jobs:
    subprocess.run([sys.executable,str(ROOT/'tools/capture_reference.py'),*args,'--vdp'],cwd=ROOT,check=True)
