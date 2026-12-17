#!/usr/bin/env python3
"""Build the diagnostic's intermediate stage and packrom dependency metadata."""
from pathlib import Path
import subprocess
from stage_container import build_dependency

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'default/stage-diag'
properties = 'name=Oregon stage diagnostic\nauthor=Uzebox port\nyear=2026\nspiram=2\ndesc=Isolated embedded stage round trip\n'
(OUT / 'inner.properties').write_text(properties)
subprocess.run([str(ROOT.parents[1] / 'bin/packrom'), str(OUT / '1/stage.hex'),
                str(OUT / '1/stage.uze'), str(OUT / 'inner.properties')], check=True)
dependency, entries = build_dependency(b'', [(1, (OUT / '1/stage.uze').read_bytes())])
(OUT / 'STAGES.BIN').write_bytes(dependency)
(OUT / 'outer.properties').write_text(properties+'dependency=stage-diag/STAGES.BIN\n')
print(f'Diagnostic embedded stage: offset={entries[0]["offset"]}, length={entries[0]["length"]}')
