"""Exercise retained rows with camera reversals, blood, shots and banners."""
import runpy,sys
from pathlib import Path
sys.argv=[str(Path(__file__).with_name('check_world.py')),'--retained-effects']
runpy.run_path(sys.argv[0],run_name='__main__')
