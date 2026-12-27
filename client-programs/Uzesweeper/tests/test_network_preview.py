#!/usr/bin/env python3
"""Compatibility entry point for the journal-aware preview regression suite."""
import runpy
from pathlib import Path
runpy.run_path(str(Path(__file__).with_name('test_network_coop.py')),run_name='__main__')
