#!/usr/bin/env python3
"""Alias duplicate D3thAdd3r frame maps to frame 6 after gconvert."""
from pathlib import Path
import argparse, re

ap = argparse.ArgumentParser()
ap.add_argument('file', type=Path)
ap.add_argument('frame', choices=['4','5'])
ns = ap.parse_args()
text = ns.file.read_text()
name = f'da_logo_map_f{ns.frame}'
pat = re.compile(rf'const unsigned char {name}\[\] PROGMEM =\{{.*?\n\}};\n', re.S)
rep = (f'/* Frames 4, 5 and 6 share the same 10x2 index map. Alias frame 6 '
       f'to avoid duplicate PROGMEM and avr-gcc 5.4 -Wuninitialized noise. */\n'
       f'#define {name} da_logo_map_f6\n')
new, n = pat.subn(rep, text, count=1)
if n != 1:
    raise SystemExit(f'ERROR: could not locate {name} in {ns.file}')
ns.file.write_text(new)
