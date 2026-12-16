#!/usr/bin/env python3
"""Prepare the single-file automatic download without claiming release qualification."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--commit', required=True)
    parser.add_argument('--repository', required=True)
    args = parser.parse_args()
    if not re.fullmatch(r'[0-9a-f]{40}', args.commit):
        parser.error('--commit must be a full Git commit SHA')
    if not re.fullmatch(r'[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+', args.repository):
        parser.error('--repository must be owner/name')
    root = Path(__file__).resolve().parents[1]
    subprocess.run(['python3', str(root / 'tools/package.py'), 'verify'], check=True)
    sections = subprocess.check_output(
        ['avr-size', '-A', str(root / 'build/MiniGolf.elf')], text=True)
    sizes = {m[0]: int(m[1]) for m in re.findall(r'^(\.[\w.]+)\s+(\d+)\s+', sections, re.M)}
    flash = sizes.get('.text', 0) + sizes.get('.data', 0)
    sram = sum(sizes.get(name, 0) for name in ('.data', '.bss', '.noinit'))
    if not 0 < flash <= 61440 or not 0 < sram <= 4096 - 128:
        raise SystemExit(f'Memory gate failed: flash={flash}, static SRAM={sram}')
    meta = json.loads((root / 'official-rom.json').read_text())
    image = root / 'build/MINIGOLF.UZE'
    info = {
        'source_commit': args.commit,
        'source_url': f'https://github.com/{args.repository}/tree/{args.commit}/client-programs/MiniGolf',
        'version': meta['version'],
        'build': meta['build'],
        'rom_sha256': hashlib.sha256(image.read_bytes()).hexdigest(),
        'rom_bytes': image.stat().st_size,
        'flash_bytes': flash,
        'static_sram_bytes': sram,
        'compiler': subprocess.check_output(['avr-gcc', '--version'], text=True).splitlines()[0],
        'checks': ['host ASan/UBSan regressions', 'single-file padded UZE with appended dependency payload', 'flash/static SRAM limits'],
        'qualification': 'Automatic main build; emulator and physical hardware qualification are separate checks.',
    }
    out = root / 'build/ci-release'
    out.mkdir(exist_ok=False)
    shutil.copy2(image, out / image.name)
    (out / 'build.json').write_text(json.dumps(info, indent=2) + '\n')
    (out / 'SHA256SUMS.txt').write_text(''.join(
        hashlib.sha256((out / name).read_bytes()).hexdigest() + '  ' + name + '\n'
        for name in ('MINIGOLF.UZE', 'build.json')))
    print(json.dumps(info, indent=2))


if __name__ == '__main__':
    main()
