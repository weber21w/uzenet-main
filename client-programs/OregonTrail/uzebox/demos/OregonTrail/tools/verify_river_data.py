#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
b=(ROOT/'reference/extracted/side1/VAR.BIN').read_bytes()
off=b.index(b'RC')
assert b[off:off+9] == b'RC\x81\x00\x02\x00\x06\x00\x04'

def apfloat(x):
    e=x[0]
    if not e: return 0.0
    sign=-1.0 if (x[1]&0x80) else 1.0
    m=int.from_bytes(bytes([x[1]&0x7f,x[2],x[3],x[4]]),'big')
    return sign*(1.0+m/(1<<31))*(2.0**(e-0x81))

vals=[apfloat(b[off+9+i*5:off+14+i*5]) for i in range(24)]
# Applesoft stores the first subscript fastest: RC(0..3, field 0..5).
rows=[[vals[f*4+r] for f in range(6)] for r in range(4)]
expected=[
    [1.0,600.0,3.0,0.0,3.0,2.0],   # Kansas River: ferry
    [1.0,220.0,2.0,1.0,2.0,0.0],   # Big Blue River
    [20.0,400.0,5.0,2.0,12.0,2.0], # Green River: ferry
    [6.0,1000.0,7.0,2.0,9.0,1.0],  # Snake River: Shoshoni guide
]
assert rows==expected, (rows,expected)
river=(ROOT/'disk/BASIC/RIVER.LIB.txt').read_text(errors='replace')
cross=(ROOT/'disk/BASIC/CROSS.LIB.txt').read_text(errors='replace')
floatp=(ROOT/'disk/FLOAT.txt').read_text(errors='replace')
for s in ('attempt to ford the river','caulk wagon and float it across','take a ferry across'):
    assert s in river
assert '& RFL,"RIVER.IMA"' in cross
assert '& DUN,"RIVER.PCK"' in floatp
src=(ROOT/'startup_flow.c').read_text()
for token in ('normal_river_crossing','resolve_river_ford','resolve_river_float','resolve_river_ferry','resolve_river_guide','river_optional'):
    assert token in src, token
print('Oregon river data: PASS')
for name,row in zip(('Kansas','Big Blue','Green','Snake'),rows):
    print(f'  {name}: base depth={row[0]:g} width={row[1]:g} speed={row[2]:g} RB={row[3]:g} optional={row[5]:g}')
print('  regular crossings: RIVER.LIB + CROSS.LIB + RIVER.IMA')
print('  Columbia rafting: separate FLOAT program + RIVER.PCK + ORSPRITE.IMA')
