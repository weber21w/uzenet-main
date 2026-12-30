#!/usr/bin/env python3
"""Create a private Uzebox kernel tree with Mode 23 pointer flipping enabled."""
from pathlib import Path
import argparse, shutil

ap=argparse.ArgumentParser()
ap.add_argument('--kernel',required=True,type=Path)
ap.add_argument('--shadow',required=True,type=Path)
ap.add_argument('--asm',required=True,type=Path)
a=ap.parse_args()
if a.shadow.exists(): shutil.rmtree(a.shadow)
shutil.copytree(a.kernel,a.shadow)
vm=a.shadow/'videoMode23'
if not vm.is_dir(): raise SystemExit(f'missing {vm}')
shutil.copy2(a.asm,vm/'videoMode23.s')
hp=vm/'videoMode23.h'
h=hp.read_text()
if 'VM23_POINTER_FLIP' not in h:
    guard='#define VIDEOMODE23_H'
    if guard not in h: raise SystemExit('unexpected videoMode23.h include guard')
    h=h.replace(guard,guard+'\n\n#define VM23_POINTER_FLIP 1\n#define VM23_LATCHED_POINTER_FLIP 1',1)
if 'extern u8 sBuffer[VM23_BUFFER_SIZE];' in h:
    h=h.replace('extern u8 sBuffer[VM23_BUFFER_SIZE];','extern u8 *sBuffer;',1)
elif 'extern u8 *sBuffer;' not in h:
    raise SystemExit('unexpected sBuffer declaration in videoMode23.h')
hp.write_text(h)
print(f'prepared pointer-flip Mode 23 kernel shadow at {a.shadow}')
