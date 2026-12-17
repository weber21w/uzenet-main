#!/usr/bin/env python3
from pathlib import Path
import re
ROOT=Path(__file__).resolve().parents[1]
b=(ROOT/'reference/extracted/side1/VAR.BIN').read_bytes(); BASE=0x9902

def apfloat(x):
    e=x[0]
    if not e:return 0.0
    sign=-1.0 if x[1]&0x80 else 1.0
    m=int.from_bytes(bytes([x[1]&0x7f,x[2],x[3],x[4]]),'big')
    return sign*(1.0+m/(1<<31))*(2.0**(e-0x81))

# LM$ descriptor is identifiable as L + high-bit M, 2-D, 18x4 strings.
p=b.index(bytes([ord('L'),ord('M')|0x80]))
assert b[p+4]==2 and b[p+5:p+9]==bytes([0,4,0,18])
vals=[]; d=p+9
for i in range(72):
    ln=b[d+i*3]; addr=b[d+i*3+1]|(b[d+i*3+2]<<8); off=addr-BASE
    vals.append(b[off:off+ln].decode('latin1'))
landmarks=[[vals[f*18+lm] for f in range(4)] for lm in range(18)]
expected_names=[
 'Independence','the Kansas River crossing','the Big Blue River crossing','Fort Kearney','Chimney Rock','Fort Laramie','Independence Rock','South Pass','Fort Bridger','Green River crossing','Soda Springs','Fort Hall','the Snake River crossing','Fort Boise','the Blue Mountains','Fort Walla Walla','The Dalles','the Willamette Valley']
assert [r[0] for r in landmarks]==expected_names
assert [r[2] for r in landmarks]==['0','1','2','3','4','5','6','7','9','10','11','12','13','14','15','17','18','99']
assert landmarks[7][3]=='8' and landmarks[14][3]=='16'

# Numeric LM() descriptor: reverse dimension bytes 3x19, then 57 Applesoft floats.
p=b.index(b'LM\x26\x01\x02\x00\x03\x00\x13'); d=p+9
v=[apfloat(b[d+i*5:d+i*5+5]) for i in range(57)]
routes=[[int(v[f*19+r]) for f in range(3)] for r in range(19)]
expected_routes=[
 [102,20,1],[83,20,2],[119,20,3],[250,20,4],[86,20,5],[190,12,6],[102,12,7],[57,12,9],[125,12,8],[162,12,10],[144,12,10],[57,12,11],[182,12,12],[114,12,13],[160,12,14],[55,12,15],[125,12,16],[120,12,16],[100,12,17]]
assert routes==expected_routes

src=(ROOT/'startup_flow.c').read_text()
for token in ('trail_route_distance[19]','trail_secondary_route[18]','choose_branch_route','normal_river_crossing','resolve_river_guide','draw_cold_pck'):
    assert token in src, token
cache=(ROOT/'data/generated/sd/runtime_cache.inc').read_text()
for i in range(0,18):
    assert f'OTDEP_L{i}_PCK_OFFSET' in cache
for i in range(5,18):
    assert f'OTCACHE_MS{i}_BIN_OFFSET' in cache
assert 'OTDEP_M0_PCK_OFFSET' in cache
rc=(ROOT/'resource_cache.c').read_text()
assert 'OregonDependencyLoadToSpi' in rc and 'OTDEPENDENCY_TOTAL_BYTES' in rc
print('Oregon route/streaming data: PASS')
print('  landmarks: 18; numeric route rows: 19')
print('  river landmarks: Kansas(1), Big Blue(2), Green(9), Snake(12)')
print('  branch landmarks: South Pass, Blue Mountains')
print('  L0..L17 + M0: cold PCK dependency streaming; MS5..MS17 resident')
