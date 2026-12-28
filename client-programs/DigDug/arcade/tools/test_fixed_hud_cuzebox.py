#!/usr/bin/env python3
"""Compatibility entry point for the current scrolling-HUD regression."""
import runpy
from pathlib import Path
runpy.run_path(str(Path(__file__).with_name('test_scrolling_hud_cuzebox.py')),run_name='__main__')
