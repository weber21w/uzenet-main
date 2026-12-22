"""Compatibility entry point for the current SD-backed local score checks."""
from pathlib import Path
import runpy
runpy.run_path(str(Path(__file__).with_name('check_joust_sd_scores.py')),run_name='__main__')
