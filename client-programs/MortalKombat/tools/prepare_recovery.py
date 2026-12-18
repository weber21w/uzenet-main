"""Snapshot fresh base exports before allocating compact recovery artwork."""
import json, shutil
from pathlib import Path

out=Path(__file__).resolve().parents[1]/'build/actors'
meta=json.loads((out/'assets.json').read_text())
assert 'recovery_sequences' not in meta, 'Run fresh base artwork exports before replacing the recovery baseline'
backup=out/'recovery-baseline'
backup.mkdir(exist_ok=True)
for name in ('assets.json','MK.DAT','movement_assets.h'):
    shutil.copyfile(out/name,backup/name)
