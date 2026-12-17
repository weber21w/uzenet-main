#!/usr/bin/env python3
from pathlib import Path
import json,struct,hashlib
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'data/generated/sd'; PACK=OUT/'OTDATA.BIN'; META=OUT/'manifest.json'
def fail(s): raise SystemExit('ERROR: '+s)
def fnv(data):
 h=0x811C9DC5
 for i,b in enumerate(data):
  if 12<=i<16: b=0
  h=((h^b)*0x01000193)&0xffffffff
 return h
if not PACK.exists() or not META.exists(): fail('runtime cache not generated')
b=PACK.read_bytes(); m=json.loads(META.read_text())
if b[:4]!=b'OTC1' or b[4]!=1 or b[5]!=1: fail('header magic/version/side')
sectors=struct.unpack_from('<H',b,10)[0]; stored=struct.unpack_from('<I',b,12)[0]
preload=m.get('preload_bytes',sectors*512)
if preload!=sectors*512 or preload>65536 or preload>len(b): fail('preload size/bank constraint')
# Resident trading/text tables use two additional startup fields. The hard
# bank-1 bound is 128 sectors, with no runtime sidecar files on the SD card.
if sectors>128: fail(f'{sectors} sectors exceeds the 64-KiB resident bank')
if fnv(b[:preload])!=stored: fail('preload FNV mismatch')
raw=derived=0
for e in m['entries']:
 data=b[e['offset']:e['offset']+e['length']]
 if e['offset']+e['length']>preload: fail('resident entry outside preload '+e['name'])
 if hashlib.sha256(data).hexdigest()!=e['sha256']: fail('manifest hash '+e['name'])
 if e['flags']==0:
  src=ROOT/e['source']; raw+=1
  if not src.exists() or data!=src.read_bytes(): fail('raw payload differs: '+e['name'])
 else:
  src=ROOT/'data/generated'/e['source']; derived+=1
  if not src.exists() or data!=src.read_bytes(): fail('derived payload differs: '+e['name'])
for e in m.get('cold_entries',[]):
 data=b[e['offset']:e['offset']+e['length']]
 src=ROOT/e['source']
 if not src.exists() or data!=src.read_bytes(): fail('cold payload differs: '+e['name'])
 if hashlib.sha256(data).hexdigest()!=e['sha256']: fail('cold hash '+e['name'])
seq_expect={
 'OREGON1.SEQ':(3840,b'A trader named Jim\r'),
 'OREGON2.SEQ':(9216,b'A Sioux brave\r'),
 'HISCORE.SEQ':(512,b'Stephen Meek\r'),
 'TOMB.SEQ':(256,None),
}
for name,(size,prefix) in seq_expect.items():
 matches=[e for e in m['entries'] if e['name']==name]
 if not matches: fail('missing fixed-record sequence '+name)
 e=matches[0]; data=b[e['offset']:e['offset']+e['length']]
 if len(data)!=size: fail(f'{name} length {len(data)} != {size}')
 if prefix and not data.startswith(prefix): fail(name+' lost its first text bytes')
for i in range(0,18):
 if not any(e['name']==f'L{i}.PCK' for e in m.get('cold_entries',[])): fail(f'missing cold L{i}.PCK')
if not any(e['name']=='M0.PCK' for e in m.get('cold_entries',[])): fail('missing cold M0.PCK')
if not any(e['name']=='UZEBLOB' for e in m['entries']): fail('missing resident UZEBLOB')
print('Oregon runtime cache/dependency preflight: PASS')
print(f'  dependency: {len(b)} bytes; preload {preload} bytes / {sectors} sectors')
print(f'  resident: {len(m["entries"])} entries; cold: {len(m.get("cold_entries",[]))} entries')
print(f'  FNV-1a preload: {stored:08X}')
print(f'  one sector/field minimum preload: {sectors/60:.2f} s; title minimum: 2.00 s')
