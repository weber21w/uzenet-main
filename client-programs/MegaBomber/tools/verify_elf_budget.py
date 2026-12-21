#!/usr/bin/env python3
"""Fail before packrom if a map ELF exceeds the bootloader's 60 KiB program budget."""
from pathlib import Path
import re, subprocess, sys
MAX_PROG=61440
if len(sys.argv)!=2:
    raise SystemExit(f"usage: {Path(sys.argv[0]).name} MegaBomber.elf")
p=Path(sys.argv[1])
from avr_elf_size import avr_size  # GCC14-PORT: toolchain-neutral sizes
n,_data=avr_size(p)
if n>MAX_PROG:
    raise SystemExit(f'ERROR: {p}: real program {n} bytes exceeds 60K UZE budget by {n-MAX_PROG} bytes; refusing to let packrom truncate it')
print(f'{p}: real program {n}/{MAX_PROG} bytes, {MAX_PROG-n} bytes free')
