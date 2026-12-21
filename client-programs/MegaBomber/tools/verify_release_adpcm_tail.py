#!/usr/bin/env python3
"""Verify that the final self-contained UZE ends with the exact ADPCM payload.

MegaBomber's ADPCM payloads are sector-aligned and are the final bytes appended
by build_uze_bundle.py.  Comparing the release tail byte-for-byte catches stale
or mismatched packed audio before hardware runtime verification has to diagnose
it.
"""
from pathlib import Path
import argparse

ap=argparse.ArgumentParser()
ap.add_argument('release',type=Path)
ap.add_argument('adpcm',type=Path)
a=ap.parse_args()
r=a.release.read_bytes(); d=a.adpcm.read_bytes()
if not d or len(r)<len(d):
    raise SystemExit(f'ERROR: {a.release} is too small for {a.adpcm}')
if r[-len(d):] != d:
    # Report first differing byte relative to payload start.
    got=r[-len(d):]
    for i,(x,y) in enumerate(zip(got,d)):
        if x!=y:
            raise SystemExit(f'ERROR: final UZE ADPCM payload differs at +0x{i:X}: release={x:02X} source={y:02X}')
    raise SystemExit('ERROR: final UZE ADPCM payload differs')
print(f'PASS: {a.release} ends with exact {a.adpcm} payload ({len(d)} bytes)')
