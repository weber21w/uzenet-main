#!/usr/bin/env python3
"""Preflight checks for the Oregon Trail 280x192 Uzebox renderer test.

This validates generated assets and source-level renderer invariants. It does
not replace an AVR link/disassembly or a CUzeBox/real-hardware timing test.
"""
from pathlib import Path
import hashlib
import json
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
LINEAR = 40 * 192
RENDER_SPAN = LINEAR + 2


def fail(msg: str) -> None:
    raise SystemExit(f"PRECHECK FAIL: {msg}")


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open('rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


def main() -> int:
    disks = [
        ROOT / 'reference/disks/Oregon_Trail_Disk_1_of_2.dsk',
        ROOT / 'reference/disks/Oregon_Trail_Disk_2_of_2.dsk',
    ]
    for p in disks:
        if not p.exists() or p.stat().st_size != 143360:
            fail(f'{p} is missing or is not a 143360-byte DOS 3.3 disk image')

    asset_dir = ROOT / 'data/generated/landmarks'
    manifest_path = asset_dir / 'manifest.json'
    if not manifest_path.exists():
        fail('generated landmark manifest is missing')
    manifest = json.loads(manifest_path.read_text())
    if len(manifest) != 21:
        fail(f'expected 21 PCK screens, found {len(manifest)}')

    original_hgrs = [asset_dir / item['output'] for item in manifest]
    if any(not p.exists() for p in original_hgrs):
        fail('one or more manifest HGR screens are missing')
    bad = [(p.name, p.stat().st_size) for p in original_hgrs if p.stat().st_size != LINEAR]
    if bad:
        fail(f'non-7680-byte original HGR assets: {bad}')

    status_hgr = asset_dir / 'STATUS.hgr'
    if not status_hgr.exists() or status_hgr.stat().st_size != LINEAR:
        fail('STATUS.hgr mixed-mode bring-up backdrop is missing or wrong-sized')

    test_inc = asset_dir / 'test_scene_progmem.inc'
    if not test_inc.exists():
        fail('test_scene_progmem.inc is missing; run the generated target first')
    inc_bytes = len(re.findall(r'0x[0-9A-Fa-f]{2}', test_inc.read_text()))
    if inc_bytes != LINEAR:
        fail(f'test_scene_progmem.inc contains {inc_bytes} bytes, expected {LINEAR}')

    codelets = (ROOT / 'videoModeApple2/a2hgr_codelets.inc').read_text()
    labels = re.findall(r'^a2hgr_pattern_[0-9]{3}:$', codelets, re.M)
    if len(labels) != 401:
        fail(f'expected 401 shared HGR codelets, found {len(labels)}')

    text_codelets = (ROOT / 'videoModeApple2/a2text_codelets.inc').read_text()
    text_labels = re.findall(r'^a2text_[0-9a-f]{2}:$', text_codelets, re.M)
    if len(text_labels) != 256:
        fail(f'expected 256 generated text codelets, found {len(text_labels)}')
    font_inc = (ROOT / 'videoModeApple2/a2text_font.inc').read_text()
    font_bytes = len(re.findall(r'0x[0-9A-Fa-f]{2}', font_inc))
    if font_bytes != 2048:
        fail(f'text font contains {font_bytes} bytes, expected 2048')

    if RENDER_SPAN >= 65536:
        fail('render span no longer fits in one 64 KiB SPI-RAM bank')

    # Reuse the exhaustive renderer and custom-audio timing checkers.
    subprocess.run([sys.executable, str(ROOT / 'tools/verify_a2hgr_timing.py')],
                   cwd=ROOT, check=True)
    subprocess.run([sys.executable, str(ROOT / 'tools/verify_a2text_timing.py')],
                   cwd=ROOT, check=True)
    subprocess.run([sys.executable, str(ROOT / 'tools/verify_oregon_audio_timing.py')],
                   cwd=ROOT, check=True)
    subprocess.run([sys.executable, str(ROOT / 'tools/verify_mecc_music.py')],
                   cwd=ROOT, check=True)
    subprocess.run([sys.executable, str(ROOT / 'tools/verify_route_data.py')],
                   cwd=ROOT, check=True)
    subprocess.run([sys.executable, str(ROOT / 'tools/verify_runtime_blob.py')],
                   cwd=ROOT, check=True)
    subprocess.run([sys.executable, str(ROOT / 'tools/verify_production_build_config.py')],
                   cwd=ROOT, check=True)

    print('\nOregon Trail project preflight: PASS')
    print(f'  original disks: 2 x 143360 bytes')
    print(f'  original PCK screens: {len(original_hgrs)} x {LINEAR} bytes')
    print(f'  mixed STATUS backdrop: {status_hgr.stat().st_size} bytes')
    print(f'  renderer visible/span: {LINEAR}/{RENDER_SPAN} SPI-RAM bytes')
    print(f'  selected flash test asset: {inc_bytes} bytes')
    print(f'  HGR codelets: {len(labels)}')
    print(f'  text codelets/font: {len(text_labels)} / {font_bytes} bytes')
    print(f'  disk1 sha256: {sha256(disks[0])}')
    print(f'  disk2 sha256: {sha256(disks[1])}')

    tools = {name: shutil.which(name) for name in ('avr-gcc','avr-objdump','avr-size')}
    if all(tools.values()):
        print('  AVR toolchain: found')
    else:
        missing = ', '.join(k for k,v in tools.items() if not v)
        print(f'  AVR toolchain: not present here ({missing})')
        print('  NOTE: run make on the normal Uzebox development tree for final build/disassembly validation.')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
