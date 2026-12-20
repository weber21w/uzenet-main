#!/usr/bin/env python3
"""Fetch and verify the public v1.2 ROM and frozen build inputs; never overwrite different files."""
import argparse
import hashlib
import io
import json
from pathlib import Path
import tarfile
import urllib.request
import zipfile

ORIGIN = 'https://uzenet.us/downloads/untool-2026121005/'
INPUT_ORIGIN = 'https://uzenet.us/downloads/untool-build-inputs/5094f0d3353dac0d3c4e3c365c7884bcb3494546eadc2c1b6d636ade06b1a172/'
SOURCE_SHA256 = '5094f0d3353dac0d3c4e3c365c7884bcb3494546eadc2c1b6d636ade06b1a172'
CACHE_PATH = Path('build/release-inputs') / SOURCE_SHA256 / 'inputs.tar.gz'
ROM_SHA256 = 'bb01d4439c4b5ac2e98b91059c8f68d0de1224e3692a1cbd6b8fb293d9857296'


def digest(data):
    return hashlib.sha256(data).hexdigest()


def verified_download(name, expected, origin=ORIGIN):
    with urllib.request.urlopen(origin + name, timeout=60) as response:
        data = response.read()
    if digest(data) != expected:
        raise SystemExit('Release checksum mismatch: ' + name)
    return data


def espressif_inputs(root, check):
    """The stock Espressif NonOS AT files that UN_TOOL bundles. They match *.bin
    in .gitignore, so they come from Espressif's archive, each checked against
    third_party/espressif-nonos-at/PROVENANCE.json."""
    folder = root / 'third_party/espressif-nonos-at'
    provenance = json.loads((folder / 'PROVENANCE.json').read_text())
    wanted = {folder / name: sha for name, sha in provenance['files'].items()}
    present = {path: path.read_bytes() for path in wanted if path.is_file() and not path.is_symlink()}
    if len(present) == len(wanted):
        return [(path, data, 0o644) for path, data in present.items()]
    if check:
        raise SystemExit('Missing Espressif input: ' + str(next(p for p in wanted if p not in present)))
    archive = verified_download('', provenance['source_sha256'], provenance['source_url'])
    pending = []
    with zipfile.ZipFile(io.BytesIO(archive)) as bundle:
        for name, member in provenance['archive_paths'].items():
            data = bundle.read(member)
            if digest(data) != provenance['files'][name]:
                raise SystemExit('Espressif checksum mismatch: ' + name)
            pending.append((folder / name, data, 0o644))
    return pending


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='check cached inputs without network access')
    parser.add_argument('--rom', action='store_true', help='also fetch the exact published single-file ROM')
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    cache = root / CACHE_PATH
    if cache.is_symlink():
        raise SystemExit('Refusing source archive symlink')
    if cache.exists():
        data = cache.read_bytes()
        if digest(data) != SOURCE_SHA256:
            raise SystemExit('Cached source archive differs; preserve and review it: ' + str(cache))
    elif args.check:
        raise SystemExit('Missing cached source archive: ' + str(cache))
    else:
        data = verified_download('inputs.tar.gz', SOURCE_SHA256, INPUT_ORIGIN)
    pending = [(cache, data, 0o644)]
    prefix = 'client-programs/UNTool/build/firmware/'
    with tarfile.open(fileobj=io.BytesIO(data), mode='r:gz') as archive:
        for member in archive.getmembers():
            if member.name in (prefix + 'UZENET4.DEP', prefix + 'UZCA.BIN'):
                target = root / 'build/firmware' / Path(member.name).name
            elif member.name.startswith('uzebox/'):
                target = root / 'build' / member.name
            else:
                continue
            if not member.isfile() or '..' in Path(member.name).parts or Path(member.name).is_absolute():
                raise SystemExit('Unsafe release archive member: ' + member.name)
            pending.append((target, archive.extractfile(member).read(), member.mode & 0o777))
    required = {root / 'build/firmware/UZENET4.DEP', root / 'build/firmware/UZCA.BIN',
                root / 'build/uzebox/kernel/uzeboxCore.c',
                root / 'build/uzebox/tools/bootjacker/default/BJTOV5.UZE'}
    if not required.issubset({item[0] for item in pending}):
        raise SystemExit('Release source archive is missing required build inputs')
    if args.rom:
        target = root / 'build/release/UN_TOOL.UZE'
        if target.is_symlink():
            raise SystemExit('Refusing ROM symlink')
        if target.exists():
            rom = target.read_bytes()
            if digest(rom) != ROM_SHA256:
                raise SystemExit('Existing ROM differs; preserve and review it: ' + str(target))
        elif args.check:
            raise SystemExit('Missing published ROM: ' + str(target))
        else:
            rom = verified_download('UN_TOOL.UZE', ROM_SHA256)
        pending.append((target, rom, 0o644))
    pending += espressif_inputs(root, args.check)
    # Check the entire set before adding files, and preserve any existing local changes.
    missing = []
    for target, payload, mode in pending:
        if any(parent.is_symlink() for parent in (target, *target.parents)):
            raise SystemExit('Refusing symlink in input path: ' + str(target))
        if target.exists():
            if target.read_bytes() != payload:
                raise SystemExit('Existing input differs; preserve and review it: ' + str(target))
        elif args.check:
            raise SystemExit('Missing build input: ' + str(target))
        else:
            missing.append((target, payload, mode))
    for target, payload, mode in missing:
        target.parent.mkdir(parents=True, exist_ok=True)
        with target.open('xb') as output:
            output.write(payload)
        target.chmod(mode)
    print('Verified', len(pending), 'release inputs; added', len(missing))
    if args.rom:
        print('Published ROM:', root / 'build/release/UN_TOOL.UZE')


if __name__ == '__main__':
    main()
