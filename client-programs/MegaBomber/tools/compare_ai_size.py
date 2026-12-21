#!/usr/bin/env python3
"""Compare release-equivalent MegaBomber ELFs with and without CPU AI."""
from pathlib import Path
import re, subprocess, sys

if len(sys.argv) != 3:
    raise SystemExit(f"usage: {Path(sys.argv[0]).name} ai-on.elf ai-off.elf")

from avr_elf_size import avr_size  # GCC14-PORT: toolchain-neutral sizes

on_p,on_d=avr_size(Path(sys.argv[1]))
off_p,off_d=avr_size(Path(sys.argv[2]))
dp=on_p-off_p
dd=on_d-off_d
print('MegaBomber CPU AI linked footprint')
print('==================================')
print(f'AI enabled : program {on_p:5d} bytes, data {on_d:4d} bytes')
print(f'AI disabled: program {off_p:5d} bytes, data {off_d:4d} bytes')
print(f'AI delta   : program {dp:5d} bytes, data {dd:4d} bytes')
if on_p:
    print(f'             {dp*100.0/on_p:5.2f}% of AI-enabled program image')
print('\nThe program delta is the exact linked flash cost for this configuration under LTO;')
print('the data delta is AI-only static SRAM removed by MB_DISABLE_AI.')
