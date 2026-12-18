"""Exercise cached victim poses through the independent full-frame renderer check."""
import runpy,sys
from pathlib import Path
sys.argv.append("--throws")
runpy.run_path(str(Path(__file__).with_name("check_world.py")),run_name="__main__")
