#!/usr/bin/env python3
"""Run existing Room contracts and MegaBomber TLS regressions after shared fixes."""
from pathlib import Path
import subprocess, sys
root=Path(sys.argv[1]).resolve()
for name in ['test_megabomber_pair_protocol.py','test_compact_protocol.py',
             'test_megabomber_stateless_e2e.py','test_megabomber_multilocal.py',
             'test_megabomber_late_join.py','test_megabomber_solo_start.py']:
    subprocess.run([sys.executable,str(root/name)],cwd=root,check=True)
print('PASS existing Room contracts and MegaBomber TLS/multilocal/late-join/solo regressions')
