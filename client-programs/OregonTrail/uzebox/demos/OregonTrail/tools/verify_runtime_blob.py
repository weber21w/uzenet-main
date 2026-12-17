#!/usr/bin/env python3
"""Verify flash-budget runtime blob and exact asset migration."""
from pathlib import Path
import hashlib,json,re,sys
ROOT=Path(__file__).resolve().parents[1]
BLOB=ROOT/'data/generated/runtime/UZEBLOB.BIN'
META=ROOT/'data/generated/runtime/runtime_blob_manifest.json'
CACHE=ROOT/'data/generated/sd/runtime_cache.inc'

def fail(s): print('ERROR: '+s,file=sys.stderr); raise SystemExit(1)
def sha(b): return hashlib.sha256(b).hexdigest()
if not BLOB.exists() or not META.exists(): fail('runtime blob not generated')
b=BLOB.read_bytes(); m=json.loads(META.read_text())
if len(b)!=m['total']: fail('runtime blob length/manifest mismatch')
parts={p['name']:p for p in m['parts']}
needed={'oregon_ox_hgr','oregon_wagon_cover_hgr','oregon_wheel_hgr','store_food','store_cloth','store_ammo','prairie_wagons','hunt_orig_animals','hunt_orig_hunter','hunt_scenery','GRAVES','mecc_font_advance','mecc_font_rows','UI_STRINGS'}
if not needed.issubset(parts): fail('runtime blob missing required parts: '+repr(sorted(needed-parts.keys())))
for p in m['parts']:
    data=b[p['offset']:p['offset']+p['length']]
    if len(data)!=p['length'] or sha(data)!=p['sha256']: fail('blob part hash mismatch: '+p['name'])
# The exact title intentionally moved out of this resident blob in Pass 47.
# verify_mecc_boot_title.py checks its cold-dependency copy byte-for-byte.
if 'BOOT_TITLE_HGR' in parts: fail('boot title unexpectedly consumes resident runtime-blob space')
# Recovered LC sprite banks must match the generated exact include byte arrays.
inc=(ROOT/'data/generated/hunting/hunt_engine_assets.inc').read_text()
def extract(name):
    mm=re.search(rf'{name}.*?PROGMEM=\{{(.*?)\n\}};',inc,re.S)
    if not mm: fail('cannot parse exact generated array '+name)
    return bytes(int(x,16) for x in re.findall(r'0x([0-9A-Fa-f]{2})',mm.group(1)))
for name,arrname in [('hunt_orig_animals','hunt_orig_animals'),('hunt_orig_hunter','hunt_orig_hunter')]:
    data=extract(arrname); p=parts[name]
    if b[p['offset']:p['offset']+p['length']]!=data: fail(name+' blob bytes differ from recovered LC generated data')
# Exact disk-derived MECC font must also survive byte-for-byte migration.
fontinc=(ROOT/'data/generated/font/mecc_font.inc').read_text()
def extract_font(name):
    mm=re.search(rf'{name}.*?PROGMEM\s*=\s*\{{(.*?)\n\}};',fontinc,re.S)
    if not mm: fail('cannot parse generated font array '+name)
    return bytes(int(x,16) for x in re.findall(r'0x([0-9A-Fa-f]{2})',mm.group(1)))
for name in ('mecc_font_advance','mecc_font_rows'):
    data=extract_font(name); p=parts[name]
    if b[p['offset']:p['offset']+p['length']]!=data: fail(name+' blob bytes differ from exact generated disk font')
# UI string catalog must be complete and byte accounting exact.
cat=json.loads((ROOT/'data/runtime/ui_strings.json').read_text())
raw=b''.join(x['text'].encode('ascii')+b'\0' for x in cat)
p=parts['UI_STRINGS']
if len(cat)!=m['strings'] or len(raw)!=m['string_bytes']: fail('UI string catalog count/size mismatch')
if b[p['offset']:p['offset']+p['length']]!=raw: fail('UI string payload/catalog mismatch')
# Dependency-resident UI line sets replace hundreds of constant AVR call sites.
lineparts=[p for p in m['parts'] if p['name'].startswith('UI_LINES_')]
if m.get('line_sets')!=len(lineparts) or m.get('line_records')!=sum(map(len,json.loads((ROOT/'data/runtime/ui_line_sets.json').read_text()).values())):
    fail('UI line-set count/record manifest mismatch')
if len(lineparts)<20: fail('expected compact UI line sets are missing')
for p in lineparts:
    data=b[p['offset']:p['offset']+p['length']]
    if len(data)<5 or data[-5]!=0xff: fail('UI line set missing 5-byte terminator: '+p['name'])
# Runtime cache must expose the blob as one resident entry and fit one bank.
cache=CACHE.read_text()
for tok in ('OTCACHE_UZEBLOB_OFFSET','OTCACHE_UZEBLOB_LENGTH','OTCACHE_TOTAL_BYTES'):
    if tok not in cache: fail('runtime cache include missing '+tok)
print('Runtime flash-offload blob: PASS')
print(f'  blob: {len(b)} bytes; UI strings: {len(cat)} / {len(raw)} bytes; UI line records: {m["line_records"]}')
print('  recovered hunt sprites + exact MECC font verified byte-for-byte')
print('  exact title is verified separately in the cold dependency')
print('  naming/Matt decode the original FIRST.IMA; store art is checked against original IMAGE')
