#!/usr/bin/env python3
from __future__ import annotations
import importlib.util
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('patch_grub',ROOT/'patch-grub.py')
m=importlib.util.module_from_spec(spec); spec.loader.exec_module(m)
sample='''set timeout=30\nmenuentry "Try or Install Ubuntu Server" {\n    set gfxpayload=keep\n    linux /casper/vmlinuz quiet ---\n    initrd /casper/initrd\n}\nmenuentry "Test memory" {\n    linux16 /boot/memtest\n}\n'''
out=m.patch(sample)
assert out.count('Try or Install Ubuntu Server')==1
assert out.count('Install UzeNet Server 26.04 LTS')==1
assert out.index('Install UzeNet Server') < out.index('Try or Install Ubuntu Server')
assert r'autoinstall ds=nocloud\;s=/cdrom/uzenet/nocloud/' in out
stock=out[out.index('Try or Install Ubuntu Server'):]
assert 'autoinstall' not in stock.split('menuentry "Test memory"')[0]
print('PASS: UzeNet GRUB entry is added without altering stock Ubuntu entry')
