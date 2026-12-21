#!/usr/bin/env python3
"""Remove the retired gameplay timer glyph bank from every generated MapTiles[].

Each historical gameplay bank ended with 11 8x8 timer glyphs (0..9 + ':').
Every map also appended one dedicated all-black status-row tile after its
powerup/special bank.  The 8-pixel HUD row is no longer scanned out, so these
12 flash tiles are dead.  Keep them in editable leveltiles.png sources, but
strip them from generated AVR data after the normal map generators run.
"""
from pathlib import Path
import re
ROOT=Path(__file__).resolve().parents[1]
G=ROOT/'data'/'graphics'

for m in range(29):
    p=G/f'map{m}'/'tiles.inc'
    text=p.read_text()
    marker='/* Shared all-black status-row tile. */'
    # Idempotent: MAP24 currently has no dedicated rebuilder, so a source-audit
    # pass may encounter its already-stripped checked-in tiles.inc while other
    # maps have just been regenerated. In that case leave it untouched.
    if marker not in text:
        continue
    inc='#include "../powerups.inc"'
    if inc not in text:
        raise SystemExit(f'{p}: missing powerup include')
    prefix,rest=text.split(inc,1)
    starts=[x.start() for x in re.finditer(r'/\* tile \d+ \*/',prefix)]
    if len(starts)<11:
        raise SystemExit(f'{p}: only {len(starts)} direct base tiles before powerups')
    # Timer numerals/colon are always the final 11 direct common tiles.
    prefix=prefix[:starts[-11]]
    text=prefix+inc+rest

    a=text.find(marker)
    tile=text.find('/* tile ',a+len(marker))
    if tile<0:
        raise SystemExit(f'{p}: black tile block missing')
    nxt=text.find('/*',tile+3)
    close=text.find('};',tile)
    if close<0:
        raise SystemExit(f'{p}: MapTiles close missing')
    end=nxt if nxt>=0 and nxt<close else close
    text=text[:a]+text[end:]
    p.write_text(text)
print('Stripped 11 timer glyph tiles + 1 status blank tile from all 29 gameplay MapTiles banks')
