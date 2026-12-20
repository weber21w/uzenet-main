"""Generate deduplicated alpha byte bounds for the assembly renderer."""
import argparse,hashlib,json,re
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/jungle'
def main():
    p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);a=p.parse_args()
    first=int(re.search(r'OPAQUE_SPRITE_FIRST (\d+)',(O/'sprites.h').read_text())[1])
    assets=json.loads((O/'assets.json').read_text())['sprites'];data=(O/'JUNGLE.DAT').read_bytes()
    unique={};blob=bytearray();offsets=[]
    for s in assets[:first]:
        assert not s['width']%2
        stride=s['width']//2;assert 0<stride<=15
        raw=data[s['address']:s['address']+s['bytes']];assert len(raw)==stride*s['height']
        rows=[]
        for y in range(s['height']):
            solid=[i for i,b in enumerate(raw[y*stride:(y+1)*stride]) if b]
            rows.append((solid[0]<<4)|(solid[-1]+1) if solid else 0)
        key=bytes(rows)
        if key not in unique:unique[key]=len(blob);blob+=key
        offsets.append(unique[key])
    out=['/* Generated mobile sprite row byte bounds: high nibble first, low nibble end. */',
        '.section .progmem.data.renderer_bounds,"a",@progbits','renderer_bounds_offsets:',
        '.word '+','.join(map(str,offsets)),'renderer_bounds_data:']
    for i in range(0,len(blob),24):out.append('.byte '+','.join(map(str,blob[i:i+24])))
    a.output.write_text('\n'.join(out)+'\n')
    print(json.dumps(dict(sprites=first,unique_shapes=len(unique),table_bytes=first*2+len(blob),sha256=hashlib.sha256(a.output.read_bytes()).hexdigest())))
if __name__=='__main__':main()
