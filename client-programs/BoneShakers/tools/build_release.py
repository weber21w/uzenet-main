#!/usr/bin/env python3
"""Build the single deployable UZE with the bundled kernel and packrom."""
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def main():
    kernel = ROOT / 'kernel'
    packer = ROOT / 'tools/packrom/packrom.cpp'
    # Also support development from demos/BoneShakers inside a Uzebox tree.
    if not kernel.is_dir():
        kernel = ROOT.parents[1] / 'kernel'
        packer = ROOT.parents[1] / 'tools/packrom/packrom.cpp'
    binary = ROOT / 'bin'
    binary.mkdir(exist_ok=True)
    subprocess.run(['g++', '-std=c++17', '-O2', str(packer), '-o', str(binary/'packrom')], check=True)
    options = [f'KERNEL_DIR={kernel}', f'UZEBIN_DIR={binary}']
    subprocess.run(['make', '-C', str(ROOT/'default'), *options, 'clean'], check=True)
    subprocess.run(['make', '-C', str(ROOT/'default'), *options, '-j2'], check=True)
    subprocess.run(['make', '-C', str(ROOT/'default'), 'test'], check=True)
    subprocess.run(['python3', str(ROOT/'tests/test_gameplay_net.py'), '--sanitize'], check=True)
    out = ROOT / 'dist'
    out.mkdir(exist_ok=True)
    shutil.copyfile(ROOT/'default/BoneShakers.uze', out/'BONESHKR.UZE')
    subprocess.run(['python3', str(ROOT/'tools/package_rom.py'), 'verify', str(out/'BONESHKR.UZE')], check=True)


if __name__ == '__main__':
    main()
