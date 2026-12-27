#!/usr/bin/env python3
"""Build an EX-only Uzebox defines.h with a larger HSync audio slot.

The scanline ADPCM mixer does real work during HBlank instead of reading a
prebuilt PCM bank.  Stock Mode 3 exposes 225 usable HSync cycles; reserve 225
for the EX audio routine while leaving the BASE build and the user's kernel
untouched.
"""
from __future__ import annotations
import argparse
import re
from pathlib import Path

TARGET = 225


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument('--kernel', required=True, type=Path)
    ap.add_argument('--output', required=True, type=Path)
    ns = ap.parse_args()
    src = ns.kernel / 'defines.h'
    text = src.read_text()
    pattern = re.compile(r'^(\s*#\s*define\s+AUDIO_OUT_HSYNC_CYCLES\s+)([^/\r\n]+)', re.M)
    matches = list(pattern.finditer(text))
    if not matches:
        raise SystemExit(f'ERROR: AUDIO_OUT_HSYNC_CYCLES not found in {src}')
    text = pattern.sub(lambda m: f'{m.group(1)}{TARGET}', text)
    ns.output.mkdir(parents=True, exist_ok=True)
    out = ns.output / 'defines.h'
    out.write_text(text)
    print(f'generated EX defines.h: AUDIO_OUT_HSYNC_CYCLES={TARGET} ({len(matches)} definitions patched)')

if __name__ == '__main__':
    main()
