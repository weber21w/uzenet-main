#!/usr/bin/env python3
"""Toolchain-neutral AVR ELF footprint (GCC14-PORT).

Atmel's patched avr-size (avr-gcc 5.4 era) supports '-C --mcu=...', but stock
GNU binutils (used by avr-gcc 14 builds) removed that option.  Compute the
same 'Program' and 'Data' figures from the portable SysV section listing:
  Program = .text + .data (+ .bootloader)   (bytes stored in flash)
  Data    = .data + .bss + .noinit          (bytes of SRAM)
Set AVR_SIZE to override the avr-size executable (Makefiles export it).
"""
import os, re, subprocess

def avr_size(path):
    exe=os.environ.get('AVR_SIZE','avr-size')
    out=subprocess.check_output([exe,'-A',str(path)],text=True,stderr=subprocess.STDOUT)
    sec={}
    for line in out.splitlines():
        m=re.match(r'^(\.\S+)\s+(\d+)\s+\d+',line)
        if m: sec[m.group(1)]=int(m.group(2))
    if '.text' not in sec:
        raise SystemExit(f'ERROR: could not parse avr-size -A output for {path}\n{out}')
    prog=sec.get('.text',0)+sec.get('.data',0)+sec.get('.bootloader',0)
    data=sec.get('.data',0)+sec.get('.bss',0)+sec.get('.noinit',0)
    return prog,data
