"""Capture the supplied ROM's visual boot sequence and clean portrait board."""
import subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
for args in [
    ['--start','880','--end','1060','--every','4','--output','frontend-intro'],
    ['--start','1260','--end','1321','--every','60','--output','frontend-select','--inputs','tools/select-inputs.json'],
]:subprocess.run([sys.executable,str(ROOT/'tools/capture_reference.py'),*args],cwd=ROOT,check=True)
