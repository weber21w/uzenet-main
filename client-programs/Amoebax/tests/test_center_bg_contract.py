#!/usr/bin/env python3
from pathlib import Path
import subprocess
root = Path(__file__).resolve().parents[1]
inc = root / 'data' / 'amoebax_center_bg.inc'
before = inc.read_bytes()
subprocess.check_call(['python3', str(root/'tools'/'generate_center_bg.py')])
after = inc.read_bytes()
assert before == after, 'amoebax_center_bg.inc is stale relative to AXSD bundle'
print('amoebax immutable center background contract: OK')
