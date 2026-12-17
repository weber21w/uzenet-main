#!/usr/bin/env python3
"""Compatibility wrapper; use project_preflight.py for current checks."""
import runpy
from pathlib import Path
runpy.run_path(str(Path(__file__).with_name("project_preflight.py")), run_name="__main__")
