"""Independent original CPU before/after integration vectors for port physics."""
import csv,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];vectors=[]
for name in ('ryu','ken'):
    pending=None
    for tick,pc,raw in csv.reader((ROOT/f'build/reference-timing/reactions-clean-{name}/reaction-physics.csv').open()):
        b=bytes.fromhex(raw)
        if pc=='c1ef44':pending=b
        if pc!='c1f293':continue
        assert pending
        if pending[5]!=2:pending=None;continue  # Fixture's ordinary jump, not hit reaction.
        def height(r):return int.from_bytes(r[0x4c:0x4e],'little')*256-int.from_bytes(r[11:14],'little')
        vx,vy,_,_=struct.unpack_from('<hhhh',pending,0x32)
        vectors.append([pending[0x45]&63,int(pending[7]==6),height(pending),vy,vx,max(0,height(b)),struct.unpack_from('<h',b,0x34)[0]])
        pending=None
out=ROOT/'build/recovered-combat/reaction-runtime-vectors.txt'
out.write_text('\n'.join(' '.join(map(str,v)) for v in vectors)+'\n');print(len(vectors),'original reaction integration steps')
