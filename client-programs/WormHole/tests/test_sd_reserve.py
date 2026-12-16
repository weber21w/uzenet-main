#!/usr/bin/env python3
"""Run the demo's actual FatFs allocator on disposable FAT12/16/32 images."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
default = ROOT.parents[1] if (ROOT.parents[1]/'kernel/uzebox.h').exists() else ROOT.parents[2]/'uzebox-master'
KERNEL = Path(os.environ.get('UZEBOX_ROOT') or default)/'kernel/fatfs'
with tempfile.TemporaryDirectory(prefix='wormhole-fatfs-') as tmp:
    build = Path(tmp)
    for name in ('ff.h', 'ffconf.h', 'diskio.h', 'integer.h'):
        shutil.copyfile(KERNEL/name, build/name)
    # Host long is 64 bits; use the same fixed-width FatFs types as AVR.
    p = build/'integer.h'
    p.write_text(p.read_text().replace('typedef long', 'typedef int').replace('typedef unsigned long', 'typedef unsigned int'))
    p = build/'ffconf.h'
    p.write_text(p.read_text().replace('#define _WORD_ACCESS\t1', '#define _WORD_ACCESS\t0'))
    subprocess.run(['python3', ROOT/'tools/prepare_fatfs.py', KERNEL/'ff.c', build/'ff.c'], check=True)
    subprocess.run(['cc', '-std=c99', '-O2', '-Wall', '-Wextra', '-Wno-unused-function',
                    '-D_FS_READONLY=0', '-D_FS_MINIMIZE=1', '-fno-strict-aliasing',
                    '-fsanitize=address,undefined', '-fno-omit-frame-pointer',
                    '-I'+str(build), ROOT/'tests/test_sd_reserve.c', '-o', build/'test'], check=True)
    for fat, size, typ in ((12, 2*1024*1024, 1), (16, 32*1024*1024, 2), (32, 64*1024*1024, 3)):
        image = build/'card.img'
        with image.open('wb') as f:
            f.truncate(size)
        subprocess.run(['mkfs.fat', '-F', str(fat), str(image)], check=True, stdout=subprocess.DEVNULL)
        print('Testing FAT'+str(fat), flush=True)
        env = dict(os.environ, ASAN_OPTIONS='detect_leaks=0', UBSAN_OPTIONS='halt_on_error=1')
        subprocess.run([build/'test', image, str(typ)], check=True, env=env)
        subprocess.run(['fsck.fat', '-n', str(image)], check=True)
