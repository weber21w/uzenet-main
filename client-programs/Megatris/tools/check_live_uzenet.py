"""Run the current independent-owner network test."""
from pathlib import Path
import runpy
runpy.run_path(str(Path(__file__).with_name('check_owner_live.py')),run_name="__main__")
