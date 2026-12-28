#!/usr/bin/env python3
"""The descriptor submission test is superseded by full direct-scene equivalence."""
from pathlib import Path
import runpy
runpy.run_path(str(Path(__file__).with_name('test_direct_actors.py')),run_name='__main__')
