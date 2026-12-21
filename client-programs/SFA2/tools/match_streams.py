"""Locate observed fighter tile patterns in decompressed ROM streams."""
import json
from pathlib import Path
from collections import Counter

ROOT=Path(__file__).resolve().parents[1]
sizes=[(8,16),(8,32),(8,64),(16,32),(16,64),(32,64),(16,32),(16,32)]
out={}
for name in ('ryu','ken'):
    found=set()
    for f in sorted((ROOT/'build'/name).glob('*.json')):
        if int(f.stem)<2400:continue
        m=json.loads(f.read_text());v=f.with_suffix('.vram').read_bytes();o=f.with_suffix('.oam').read_bytes()
        for i in range(128):
            x,y,n,a=o[i*4:i*4+4]
            if (a>>1)&7!=6:continue
            hi=(o[512+i//4]>>((i%4)*2))&3;size=sizes[m['obj_size']][hi>>1];n|=(a&1)<<8
            if y>=224 and y+size<=256:continue
            for ty in range(size//8):
                for tx in range(size//8):
                    t=(n&256)|((n+ty*16)&240)|((n+tx)&15)
                    addr=(m['obj_base']+t*32+(m['obj_select'] if t&256 else 0))&65535
                    raw=v[addr:addr+32]
                    if any(raw):found.add(raw)
    matches=[]
    for f in sorted((ROOT/'build/streams').glob('*.bin')):
        a=f.read_bytes();ts={a[i:i+32] for i in range(0,len(a)-31,32) if any(a[i:i+32])}
        n=len(ts&found)
        if n>=3:matches.append(dict(source=int(f.stem,16),size=len(a),matched=n,tiles=len(ts),fraction=n/len(ts)))
    out[name]=dict(observed_unique_source_tiles=len(found),matches=matches)
    print(name,'source tiles',len(found),'strong stream matches',[(hex(m['source']),m['size'],round(m['fraction'],2)) for m in matches if m['fraction']>=.8],flush=True)
(ROOT/'build/extracted/stream-matches.json').write_text(json.dumps(out,indent=2))
