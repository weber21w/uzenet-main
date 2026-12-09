#!/usr/bin/env python3
"""Retrieve the pinned public emulator assets; verify every SHA-256 before use."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import tempfile
import urllib.request


def main():
    root = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=root / 'uzenet-site/try')
    parser.add_argument('--check', action='store_true', help='verify existing assets without downloading')
    args = parser.parse_args()
    manifest = json.loads((root / 'uzenet-browser/deployed-web-assets.json').read_text())
    args.output.mkdir(parents=True, exist_ok=True)
    # A complete release is downloaded and checked before any missing file is added.
    with tempfile.TemporaryDirectory(prefix='uzenet-web-assets-') as tmp:
        pending = []
        for name, expected in manifest['files'].items():
            if Path(name).name != name or name in ('.', '..'):
                raise SystemExit('Invalid asset path: ' + name)
            destination = args.output / name
            if destination.is_symlink():
                raise SystemExit('Refusing asset symlink: ' + name)
            if destination.exists():
                if hashlib.sha256(destination.read_bytes()).hexdigest() != expected:
                    raise SystemExit('Existing asset differs; preserve and review it: ' + name)
                continue
            if args.check:
                raise SystemExit('Missing pinned asset: ' + name)
            stage = Path(tmp) / name
            digest = hashlib.sha256()
            with urllib.request.urlopen(manifest['origin'] + name, timeout=60) as response, stage.open('wb') as out:
                for block in iter(lambda: response.read(1024 * 1024), b''):
                    digest.update(block)
                    out.write(block)
            if digest.hexdigest() != expected:
                raise SystemExit('Downloaded asset differs from pinned release: ' + name)
            pending.append((stage, destination))
        for stage, destination in pending:
            # Exclusive creation also protects against another process publishing here.
            with destination.open('xb') as out, stage.open('rb') as source:
                for block in iter(lambda: source.read(1024 * 1024), b''):
                    out.write(block)
                out.flush()
                os.fsync(out.fileno())
            destination.chmod(0o644)
    print('Verified', len(manifest['files']), 'pinned browser assets in', args.output)


if __name__ == '__main__':
    main()
