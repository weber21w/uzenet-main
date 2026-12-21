"""Extract the complete main graphics-transfer tables selected by each fighter.

The table bases are verified against live WRAM at player-structure offset 0x128.
This covers referenced graphics, not a proof of complete animation/state coverage.
"""
import hashlib,json,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/extracted';OUT.mkdir(exist_ok=True)
rom=(ROOT/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
streams={r['source']:r for r in json.loads((ROOT/'build/streams/manifest.json').read_text())}
tables={'ryu':(0x50013,0x500c1,0x503eb),'ken':(0x503eb,0x5049b,0x507b9)}
summary={};all_sources=set();all_tiles=set();all_data={}
for name,(mapping,start,end) in tables.items():
    wram=(ROOT/f'build/{name}/002400.wram').read_bytes()
    assert struct.unpack_from('<H',wram,0x828)[0]==start&65535
    assert wram[0x7a2]==(0 if name=='ryu' else 1)
    records=[]
    for pos in range(start,end,6):
        n=rom[pos]*32;source=int.from_bytes(rom[pos+1:pos+4],'little')-0xc00000
        assert source in streams and 0<n<=streams[source]['bytes']
        records.append(dict(offset=pos,source=source,transfer_bytes=n,control=int.from_bytes(rom[pos+4:pos+6],'little')))
    mapping_data=rom[mapping:start];assert max(mapping_data)<len(records)
    sources=sorted({r['source'] for r in records});all_sources.update(sources)
    pool=bytearray();indices=[];tiles=set()
    for source in sources:
        data=(ROOT/f'build/streams/{source:06x}.bin').read_bytes();assert len(data)%32==0
        indices.append(dict(source=source,pool_offset=len(pool),bytes=len(data)));pool+=data;all_data[source]=data
        tiles.update(data[i:i+32] for i in range(0,len(data),32))
    all_tiles.update(tiles);folder=OUT/name;folder.mkdir(exist_ok=True)
    (folder/'rom-graphics-pool.snes4bpp').write_bytes(pool)
    (folder/'rom-frame-map.bin').write_bytes(mapping_data)
    (folder/'rom-transfer-table.bin').write_bytes(rom[start:end])
    (folder/'rom-graphics-index.json').write_text(json.dumps(dict(mapping_start=mapping,table_start=start,table_end=end,records=records,streams=indices),indent=2))
    summary[name]=dict(frame_map_entries=len(mapping_data),transfer_records=len(records),unique_streams=len(sources),decoded_pool_bytes=len(pool),unique_source_tiles=len(tiles),deduplicated_source_tile_bytes=len(tiles)*32,compressed_stream_bytes=sum(streams[s]['consumed'] for s in sources),mapping_and_transfer_bytes=len(mapping_data)+end-start,max_transfer_bytes=max(r['transfer_bytes'] for r in records),pool_sha256=hashlib.sha256(pool).hexdigest())
pool=bytearray();index=[]
for source in sorted(all_sources):index.append(dict(source=source,offset=len(pool),bytes=len(all_data[source])));pool+=all_data[source]
(OUT/'shared-fighter-pool.snes4bpp').write_bytes(pool)
(OUT/'shared-fighter-pool.json').write_text(json.dumps(index,indent=2))
summary['combined']=dict(unique_streams=len(all_sources),decoded_pool_bytes=len(pool),unique_source_tiles=len(all_tiles),deduplicated_source_tile_bytes=len(all_tiles)*32,compressed_stream_bytes=sum(streams[s]['consumed'] for s in all_sources),mapping_and_transfer_bytes=sum(summary[n]['mapping_and_transfer_bytes'] for n in tables),includes='Every stream referenced by the two main transfer tables; full stream lengths retained conservatively. Separate projectile/effect/portrait tables are not claimed complete.')
(OUT/'rom-bank-measurements.json').write_text(json.dumps(summary,indent=2));print(json.dumps(summary,indent=2))
