"""Compatibility entry point: pacing now follows measured source-ROM traces."""
import runpy,shutil
from pathlib import Path
here=Path(__file__).resolve().parent
runpy.run_path(str(here/'check_native_physics.py'),run_name='__main__')
out=here.parent/'build/actors'
shutil.copyfile(out/'native-physics-checks.json',out/'pacing-checks.json')
