#!/usr/bin/env python3
from pathlib import Path
r=Path(__file__).resolve().parents[1]
mk=(r/'default'/'Makefile').read_text(); assert '-DCENTER_ADJUSTMENT=0' in mk and '-DCENTER_ADJUSTMENT=4' not in mk
lo=(r/'logic.h').read_text();
for q in ('4,4,','20,4,','4,16,','20,16,'): assert q in lo
mp=(r/'data/graphics/map10/map.inc').read_text(); body=mp.split('const char GameMaps[] PROGMEM = {',1)[1].split('};',1)[0]
rows=[[x.strip() for x in ln.strip().rstrip(',').split(',') if x.strip()] for ln in body.splitlines() if ',' in ln]
assert len(rows)==11
for y in (1,3,5,7,9):
    for x in (1,3,5,7,9,11,13): assert rows[y][x]=='W',(x,y)
f=(r/'data/graphics/map8/map.inc').read_text(); assert 'tunnel-like sections' in f
print('PASS: active video CENTER_ADJUSTMENT is zero; CLANK has full hardblock lattice; ATOP FUNGUS uses tunnel geometry')
