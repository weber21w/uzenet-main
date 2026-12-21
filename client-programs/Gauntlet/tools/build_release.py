"""Build the normal 128K cartridge from the committed asset/renderer inputs."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys

from uze_assets import ASSETS, verify

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=2)
    parser.add_argument('--verify-published', action='store_true',
                        help='require the exact build 7 SHA-256 (use a fresh checkout)')
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error('--jobs must be positive')
    frozen = ['level.h', *[name for name in ASSETS if name != 'SAVES.DAT']]
    frozen += ['scroll240sprites/' + name for name in
               ('generated.s', 'wrapped.s', 'buffered.s', 'wrap-probe.s')]
    for name in frozen:
        if not (ROOT / 'default' / name).is_file():
            raise SystemExit('Missing committed build input: default/' + name)
    command = ['make', '-C', str(ROOT / 'default'), '-j', str(args.jobs),
               'PYTHON=' + sys.executable,
               'UZENET_FW=' + str(ROOT.parent.parent / 'custom-firmware')]
    # Asset regeneration is a separate workflow requiring external NES captures.
    # -o also skips those rules' capture prerequisites in a clean checkout.
    for name in frozen:
        command += ['-o', name]
    command += ['GAUNT128.UZE', 'Gauntlet.hex', 'Gauntlet.sym', 'size']
    subprocess.run(command, check=True)
    image = (ROOT / 'default/GAUNT128.UZE').read_bytes()
    result = verify(image, ROOT / 'default')
    result['sha256'] = hashlib.sha256(image).hexdigest()
    if args.verify_published:
        manifest = json.loads((ROOT / 'release/manifest.json').read_text())
        if result['sha256'] != manifest['sha256']:
            raise SystemExit('ROM differs from published build 7; compare compiler, sources and saved slots')
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
