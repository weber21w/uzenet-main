#!/usr/bin/env python3
"""Invalidate a selected output when its build profile changes."""
import sys
from pathlib import Path
path=Path(sys.argv[1])
value=':'.join(sys.argv[2:])+'\n'
if not path.exists() or path.read_text()!=value:
    path.write_text(value)
