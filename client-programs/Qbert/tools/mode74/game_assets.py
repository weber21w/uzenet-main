#!/usr/bin/env python3
"""Build the active native NES graphics; legacy PICO-8 assets stay separate."""
from pathlib import Path
import runpy
runpy.run_path(str(Path(__file__).resolve().parents[1]/'nes/graphics.py'),run_name='__main__')
