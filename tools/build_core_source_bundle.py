#!/usr/bin/env python3
"""Package core deployment source, excluding local credentials and build trees."""
import argparse
import gzip
import hashlib
import io
import re
import os
from pathlib import Path
import tarfile

ROOT = Path(__file__).resolve().parents[1]
TREES = (
    'uzenet-identity', 'uzenet-room', 'uzenet-radio', 'uzenet-roms',
    'uzenet-lichess', 'uzenet-score', 'uzenet-api', 'uzenet-site',
    'uzenet-common', 'uzenet-unfs', 'uzenet-uzebox-client', 'custom-firmware/server', 'custom-firmware/src',
    'custom-firmware/include', 'uzenet-browser',
)
SUFFIXES = {'.c', '.h', '.inc', '.py', '.sh', '.js', '.html', '.css',
            '.json', '.md', '.txt', '.sql', '.svg', '.png', '.ico', '.S', '.s',
            '.mk', '.cfg', '.yml', '.yaml', '.toml'}
NAMES = {'Makefile', 'LICENSE', 'uzenet-account', 'uzenet-enrollment'}
SKIP = {'build', '__pycache__', '.git', '.venv', 'node_modules', 'obj', '_obj_',
        'dep', '.pytest_cache', 'sdk', 'esp-at', 'ESP8266_RTOS_SDK', 'cache'}
ROOT_FILES = (
    'install-uzenet-core.sh', 'configure-uzenet-turnstile.sh',
    'configure-room-network.py', 'SIGNUP_EMAIL.md',
    'test-uzenet-radio-live.py', 'uzenet-maintenance.py',
    'PROVISIONING_PROTOCOL_V2.md', 'UBUNTU_CORE_INSTALL.md',
    'BACKUP_RESTORE.md', 'AWS_TEST_SERVER.md', 'LICENSE',
)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    parser.add_argument('--source', type=Path, default=ROOT)
    parser.add_argument('--prefix', default='uzenet-core', choices=['uzenet-core', 'uzenet-master'])
    parser.add_argument('--profile', choices=['lightweight', 'development'], default='lightweight')
    args = parser.parse_args()
    root = args.source.resolve()
    paths = {root / name for name in ROOT_FILES}
    trees = set(TREES) | {'uzenet-firmware'}
    if args.profile == 'development':
        trees |= {p.name for p in root.glob('uzenet-*') if p.is_dir() and '.' not in p.name}
        trees |= {'iso-builder', 'tests', 'tools', 'third_party',
                  'client-programs', 'uzebox-software'}
        paths |= {p for p in root.iterdir() if p.is_file() and
                  (p.suffix in {'.sh', '.py', '.md', '.txt'} or p.name in NAMES)}
    for tree in sorted(trees):
        for directory, dirs, files in os.walk(root / tree, followlinks=False):
            dirs[:] = sorted(d for d in dirs if d not in SKIP and
                             not (Path(directory) / d).is_symlink())
            for name in files:
                path = Path(directory) / name
                if (path.parent == root / 'uzenet-site/try' and path.name in {'cuzebox.wasm', 'source.tar.gz'}) or path.suffix in SUFFIXES or path.name in NAMES or (
                    tree == 'iso-builder' and path.parent.name == 'templates'
                ):
                    paths.add(path)
    entries = []
    for path in sorted(paths):
        if path.is_symlink() or not path.resolve().is_relative_to(root):
            raise SystemExit('Refusing link: ' + str(path))
        data = path.read_bytes()
        if re.search(rb'-----BEGIN [A-Z ]*PRIVATE KEY-----\s+[A-Za-z0-9+/=]{32,}', data):
            raise SystemExit('Private key material found in: ' + str(path))
        # Preserve binary assets; normalize source from the Windows workspace.
        if path.suffix not in {'.png', '.ico', '.wasm', '.gz'}:
            data = data.replace(b'\r\n', b'\n')
        entries.append((path.relative_to(root).as_posix(), data))
    manifest = ''.join(hashlib.sha256(data).hexdigest() + '  ' + name + '\n'
                       for name, data in entries).encode()
    args.output.parent.mkdir(parents=True, exist_ok=True)
    # Exclusive creation prevents accidentally replacing a deployment artifact.
    with args.output.open('xb') as output, gzip.GzipFile(fileobj=output, mode='wb', filename='', mtime=0) as compressed, tarfile.open(fileobj=compressed, mode='w') as tar:
        for name, data in entries + [('SOURCE_SHA256SUMS', manifest)]:
            info = tarfile.TarInfo(args.prefix + '/' + name)
            info.size = len(data)
            info.mode = 0o755 if name.endswith('.sh') or Path(name).name in {
                'uzenet-account', 'uzenet-enrollment'} else 0o644
            tar.addfile(info, io.BytesIO(data))
    print(f'Packaged {len(entries)} source/assets: {args.output}')
    print('SHA256 ' + hashlib.sha256(args.output.read_bytes()).hexdigest())


if __name__ == '__main__':
    main()
