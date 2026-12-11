#!/usr/bin/env python3
"""Fail an Uzebox build when linked static SRAM leaves too little stack space."""
from __future__ import annotations
import argparse
import re
import subprocess

SECTIONS = {'.data', '.bss', '.noinit'}

def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument('elf')
    ap.add_argument('--sram', type=int, default=4096)
    ap.add_argument('--reserve', type=int, default=640)
    ap.add_argument('--avr-size', default='avr-size')
    args = ap.parse_args()
    text = subprocess.check_output([args.avr_size, '-A', args.elf], text=True)
    flash = 0
    used = 0
    found = set()
    for line in text.splitlines():
        m = re.match(r'^\s*(\.\S+)\s+(\d+)\s+', line)
        if m and m.group(1) in {'.text', '.data'}:
            flash += int(m.group(2))
        if m and m.group(1) in SECTIONS:
            used += int(m.group(2))
            found.add(m.group(1))
    if not found:
        raise SystemExit('ERROR: avr-size did not report SRAM sections')
    if flash > 61440:
        raise SystemExit(f'ERROR: program uses {flash} bytes; bootloader limit is 61440')
    free = args.sram - used
    print(f'Static SRAM: {used} bytes; linked headroom: {free} bytes; required: {args.reserve} bytes')
    if free < args.reserve:
        raise SystemExit(f'ERROR: linked SRAM leaves only {free} bytes; need at least {args.reserve}')

if __name__ == '__main__':
    main()
