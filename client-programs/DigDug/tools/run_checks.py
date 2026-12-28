#!/usr/bin/env python3
"""Run the standalone regression scripts and graphics checks."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
scripts = sorted((root / 'tools').glob('test_*.py'))
for script in scripts:
    subprocess.run([sys.executable, str(script)], cwd=root, check=True)
for name in ('validate_graphics_contract.py', 'report_mode13_asset_banks.py'):
    subprocess.run([sys.executable, str(root / 'tools' / name), '--project', str(root)], check=True)
print(f'PASS: {len(scripts)} regression scripts and both graphics checks')
