"""Build and publish the standalone 128 KB SFA2 intro hardware test."""
import os
import runpy
from pathlib import Path
os.environ['FMV_RAM128']='1'
runpy.run_path(str(Path(__file__).with_name('build_fmv.py')),run_name='__main__')
