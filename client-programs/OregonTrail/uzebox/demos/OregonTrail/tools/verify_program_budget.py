#!/usr/bin/env python3
"""Reject oversized ELFs before packrom can silently truncate above 60 KiB."""
import subprocess
import sys

line = subprocess.check_output(['avr-size', sys.argv[1]], text=True).splitlines()[1].split()
program = int(line[0])+int(line[1])
if program > 61440:
    raise SystemExit(f'ERROR: {sys.argv[1]} uses {program} bytes, exceeding the 61440-byte bootloader limit')
print(f'AVR application budget: PASS ({program}/61440 bytes, {61440-program} free)')
