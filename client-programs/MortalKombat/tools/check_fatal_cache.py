"""Verify every cached finisher against its original lossless source payload."""
import hashlib,json,struct,re
from pathlib import Path
import numpy as np
O=Path(__file__).resolve().parents[1]/'build/actors'
data=(O/'FATAL.DAT').read_bytes();bundles=json.loads((O/'fatal-cache.json').read_text())['bundles']
sprites=json.loads((O/'fatal-sprites.json').read_text())['clips'];pits=json.loads((O/'fatalities.json').read_text())['clips']
from pit_layers import build_pit_layers
backgrounds,actors=build_pit_layers(O)
# Inspect the shipped bytes, not just the packer's reconstruction. Sources stay
# in the workspace, but must not be needed to reconstruct any runtime bundle.
build=json.loads((O/'build.json').read_text())
rom=(O/'MORTALK1.UZE').read_bytes()
start=61952+sum(build[k] for k in ('combat_asset_bytes','frontend_asset_bytes','audio_asset_bytes','world_asset_bytes'))
packed=rom[start:start+build['fatality_asset_bytes']]
assert packed==(O/'FATAL_PACK.DAT').read_bytes()
source_base=json.loads((O/'fatalities.json').read_text())['bytes']
throw_bytes=json.loads((O/'fatal-runtime.json').read_text())['throw_bytes']
# Sonya's leg-grab drawings occupy only the zero tails of her own victim records.
stride=69632;sizes=json.loads((O/'throw-victim-pack.json').read_text())['record_bytes'];assert throw_bytes==stride*len(sizes)
grab=bool(json.loads((O/'assets.json').read_text()).get('native_sonya_moves'))
for i,size in enumerate(sizes):
 old=data[source_base+i*stride:source_base+(i+1)*stride];new=packed[i*stride:(i+1)*stride]
 if grab and 21<=i<28:assert new[:size]==old[:size] and not any(old[size:]),('Throw victim record',i)
 else:assert new==old,('Throw victim record',i)
cursor=throw_bytes
front=json.loads((O/'frontend.json').read_text())
slot=int(re.search(r'MK_FATAL_OFFSETS_CACHE (\d+)',(O/'cold_cache.h').read_text())[1])
table=61952+build['combat_asset_bytes']+front['effects_disk']+slot-front['effects_slot']
offsets=struct.unpack_from('<71I',rom,table)
for index,bundle in enumerate(bundles):
 count=bundle['bytes']//512
 assert offsets[index]==cursor and offsets[index+1]-cursor==count*2
 sectors=struct.unpack_from('<'+'H'*count,packed,cursor);cursor+=count*2
 assert all((sector+1)*512<=len(packed) for sector in sectors)
 reconstructed=b''.join(packed[s*512:(s+1)*512] for s in sectors)
 assert reconstructed==data[bundle['offset']:bundle['offset']+bundle['bytes']],bundle['id']
normal_frames=pit_frames=0
for bundle in bundles:
 cache=data[bundle['offset']:bundle['offset']+bundle['bytes']]
 for ident in bundle['clips']:
  original=sprites[ident]['offset'];header=struct.unpack_from('<I',cache,ident*4)[0]
  for t in range(200):
   a,x,y,w,h=struct.unpack_from('<IhBBB',cache,header+t*9)
   b,xx,yy,ww,hh=struct.unpack_from('<IhBBB',data,original+t*9)
   assert (x,y,w,h)==(xx,yy,ww,hh)
   assert cache[a:a+w*h]==data[original+b:original+b+w*h],(bundle['id'],ident,t)
   normal_frames+=1
 tiles=struct.unpack_from('<I',cache,224)[0]
 for victim in bundle['cast']:
  header=struct.unpack_from('<I',cache,(49+victim)*4)[0];original=pits[49+victim]['offset']
  for t in range(100):
   a,x,y,w,h=struct.unpack_from('<IBBBB',cache,header+t*8)
   b,xx,yy,ww,hh=struct.unpack_from('<IBBBB',data,original+t*8)
   assert (x,y,w,h)==(xx,yy,ww,hh)
   indices=np.frombuffer(cache[a:a+640],'<u2')
   pixels=np.frombuffer(cache[tiles:],np.uint8)[:bundle['pit_tiles']*32].reshape(-1,8,4)[indices].reshape(16,20,8,4).transpose(0,2,1,3).tobytes()
   expected=np.frombuffer(b''.join(backgrounds[victim][t]),np.uint8).reshape(16,20,8,4).transpose(0,2,1,3).tobytes()
   assert pixels==expected,(bundle['id'],victim,t)
   a,x,y,w,h=struct.unpack_from('<IhBBB',cache,header+800+t*9)
   xx,yy,ww,hh,raw=actors[victim][t]
   assert (x,y,w,h)==(xx,yy,ww,hh) and cache[a:a+w*h]==raw
   pit_frames+=1
 assert bundle['bytes']<=bundle['available']
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest(),matchup_bundles=len(bundles),ordinary_actor_frames=normal_frames,pit_frames=pit_frames,minimum_spare_bytes=min(b['available']-b['bytes'] for b in bundles))
report.update(shipped_bundles_reconstructed=len(bundles),runtime_archive_bytes=len(packed),throw_archive_verified=True)
(O/'fatal-cache-checks.json').write_text(json.dumps(report,indent=2));print(report)
