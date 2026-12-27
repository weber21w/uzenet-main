#!/usr/bin/env python3
"""Append the journey and raft executables to the unchanged asset prefix, then packrom it."""
import json
from pathlib import Path
import subprocess
from stage_container import build_dependency

ROOT = Path(__file__).resolve().parents[1]
stages = []
for stage_id, directory, label in [(1, 'raft-stage', 'Columbia River and Oregon arrival'),
                                    (2, 'journey-stage', 'Overland journey')]:
    out = ROOT / 'default' / directory
    subprocess.run(['python3', str(ROOT / 'tools/verify_program_budget.py'), str(out / 'stage.elf')], check=True)
    (out / 'stage.properties').write_text(f'name=Oregon Trail {directory}\nauthor=MECC (Uzebox port)\nyear=2026\nspiram=2\nkeyboard=supported\nareaweight=1\ndesc=Embedded {label}\n')
    subprocess.run([str(ROOT.parents[1] / 'bin/packrom'), str(out / 'stage.hex'),
                    str(out / 'stage.uze'), str(out / 'stage.properties')], check=True)
    stages.append((stage_id, (out / 'stage.uze').read_bytes()))
base = (ROOT / 'data/generated/sd/OTDATA.BIN').read_bytes()
payload, entries = build_dependency(base, stages)
(ROOT / 'data/generated/sd/OTRELEASE.BIN').write_bytes(payload)
(ROOT / 'data/generated/sd/stages.json').write_text(json.dumps(dict(total_bytes=len(payload),asset_bytes=len(base),stages=entries),indent=2)+'\n')
print(f'Single-file journey release payload: {len(base)} asset bytes, {len(payload)} total bytes')
