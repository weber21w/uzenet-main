#!/usr/bin/env python3
"""Preserve the existing selector order while recuring into UZLP v10 streams.

The base may be v7/v8/v9/v10 and can contain a hidden link/music tail. Only its solo
sourceIndex order is used. The curated pack must be fresh v10; existing source
indices are emitted first in their prior order, newly compatible levels follow
in source-index order. The link map is appended separately afterward.
"""
from pathlib import Path
import argparse,json,struct
MAGIC=b'UZLP'; HEADER=32; ENTRY=144; LINK_SOURCE=0xffff

def fixed_text(raw): return raw.split(b'\0',1)[0].decode('ascii','replace')

def read_pack(path,allow_versions=(7,8,9,10)):
    blob=path.read_bytes()
    if len(blob)<HEADER: raise SystemExit(f'{path}: short UZLP')
    magic,ver,hs,es,count,doff,dataoff,_=struct.unpack_from('<4sHHHHII12s',blob,0)
    if magic!=MAGIC or ver not in allow_versions or hs!=HEADER or es!=ENTRY or doff!=HEADER:
        raise SystemExit(f'{path}: unsupported UZLP')
    if dataoff!=HEADER+ENTRY*count or dataoff>len(blob): raise SystemExit(f'{path}: bad offsets')
    rows=[]
    for i in range(count):
        e=bytearray(blob[HEADER+i*ENTRY:HEADER+(i+1)*ENTRY]); src=struct.unpack_from('<H',e,106)[0]
        streams=[]
        for st in range(4):
            off,ln=struct.unpack_from('<II',e,112+st*8)
            if off<dataoff or off+ln>len(blob): raise SystemExit(f'{path}: bad stream {i}:{st}')
            streams.append(bytes(blob[off:off+ln]))
        rows.append(dict(entry=e,source=src,title=fixed_text(e[:40]),streams=streams))
    return ver,rows

def write_v10(rows,out):
    count=len(rows); dataoff=HEADER+ENTRY*count; cursor=dataoff; entries=[]; payload=bytearray()
    for r in rows:
        e=bytearray(r['entry'])
        for st,b in enumerate(r['streams']):
            struct.pack_into('<II',e,112+st*8,cursor,len(b)); payload+=b; cursor+=len(b)
        entries.append(e)
    head=struct.pack('<4sHHHHII12s',MAGIC,10,HEADER,ENTRY,count,HEADER,dataoff,b'\0'*12)
    out.write_bytes(head+b''.join(entries)+payload)

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('base',type=Path); ap.add_argument('curated',type=Path); ap.add_argument('output',type=Path); ap.add_argument('--manifest',type=Path)
    a=ap.parse_args(); _bv,base=read_pack(a.base); cv,fresh=read_pack(a.curated,(10,))
    old=[r['source'] for r in base if r['source']!=LINK_SOURCE]
    if len(set(old))!=len(old): raise SystemExit('duplicate base sourceIndex')
    fmap={r['source']:r for r in fresh}
    missing=[x for x in old if x not in fmap]
    if missing: raise SystemExit(f'{len(missing)} previous source IDs no longer accepted: {missing[:12]}')
    oldset=set(old); adds=sorted((r for r in fresh if r['source'] not in oldset),key=lambda r:r['source'])
    rows=[fmap[x] for x in old]+adds
    write_v10(rows,a.output)
    mani={'magic':'UZLP','version':10,'policy':'pass28-spi-gadgets','solo_count':len(rows),'preserved_solo_count':len(old),'added_solo_count':len(adds),'pack_bytes_without_link_music':a.output.stat().st_size,
          'levels':[{'index':i,'title':r['title'],'source_index':r['source'],'kind':'preserved' if i<len(old) else 'added','stream_sizes':[len(x) for x in r['streams']]} for i,r in enumerate(rows)]}
    (a.manifest or a.output.with_suffix('.json')).write_text(json.dumps(mani,indent=2)+'\n')
    print(f'PASS: UZLP v10 preserved {len(old)} solo + appended {len(adds)} = {len(rows)} solo; {a.output.stat().st_size} bytes before link/music')
if __name__=='__main__': main()
