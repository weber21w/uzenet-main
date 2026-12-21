"""Build the developer ROM, regenerating missing assets from explicit resources."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/audio-fifo'

def main():
    if os.environ.get('SFA2_FULL_ROSTER', '0') != '0':
        raise SystemExit('This target builds the default roster. Full-roster exports require the separate asset pipeline.')
    required = ('assets.json', 'WALK.DAT', 'roster-assets.json', 'frontend_assets.h', 'frames.inc', 'kernels.inc')
    missing = [str(OUT / name) for name in required if not (OUT / name).is_file()]
    if not missing:
        from selection_assets import roster_profile
        if json.loads((OUT/'roster-assets.json').read_text())!=roster_profile():
            subprocess.run([sys.executable,str(ROOT/'tools/refresh_selection.py')],cwd=ROOT,check=True)
    if not missing:
        from bison_warps import verify_archive
        try:
            verify_archive((OUT/'WALK.DAT').read_bytes(),json.loads((OUT/'assets.json').read_text()))
        except SystemExit:
            missing.append('Bison teleport profiles')
    if missing:
        print('Exported inputs are missing; rebuilding assets from resources and audio.', flush=True)
        subprocess.run([sys.executable, str(ROOT / 'tools/build_assets.py')], cwd=ROOT, check=True)
    subprocess.run([sys.executable, str(ROOT / 'tools/relink_fifo.py')], cwd=ROOT, check=True)
    candidate = OUT / 'SFA2.uze'
    digest = hashlib.sha256(candidate.read_bytes()).hexdigest()
    package = json.loads((OUT / 'package-checks.json').read_text())
    assert package['passed'] and package['rom_sha256'] == digest
    target = ROOT / 'default/SFA2.uze'
    temp = target.with_suffix('.tmp.uze')
    shutil.copy2(candidate, temp)
    assert hashlib.sha256(temp.read_bytes()).hexdigest() == digest
    temp.replace(target)
    record = dict(rom_sha256=digest, memory=json.loads((OUT / 'memory.json').read_text()),
                  validation='Compiled and PackRom payload verified; this target does not run emulator release tests.')
    (target.parent / 'build.json').write_text(json.dumps(record, indent=2) + '\n')
    print(f'Built {target}\nSHA256 {digest}')

if __name__ == '__main__':
    main()
