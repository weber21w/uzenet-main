#!/usr/bin/env python3
"""Build every full-screen Oregon Trail PCK asset from the extracted disks."""
from pathlib import Path
import argparse, json, sys
from PIL import Image
sys.path.insert(0,str(Path(__file__).parent))
from mecc_pck_decode import decode_pck, colmajor_to_rowmajor, hgr_rgb


def sortkey(p):
    if p.stem.startswith('L') and p.stem[1:].isdigit(): return (0,int(p.stem[1:]))
    return (1,p.stem)

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('reference',nargs='?',default='reference/extracted')
    ap.add_argument('out',nargs='?',default='data/generated/landmarks')
    a=ap.parse_args()
    ref=Path(a.reference); out=Path(a.out); out.mkdir(parents=True,exist_ok=True)
    # Side 1 wins for duplicate M0/TS; they are byte-identical on these disks.
    files={}
    for side in ('side1','side2'):
        for p in (ref/side).glob('*.PCK'):
            files.setdefault(p.name,p)
    manifest=[]
    for p in sorted(files.values(),key=sortkey):
        packed=p.read_bytes(); raw,used=decode_pck(packed)
        if len(raw)!=7680:
            raise SystemExit(f'{p}: decoded {len(raw)} bytes, expected 7680')
        row=colmajor_to_rowmajor(raw)
        (out/(p.stem+'.hgr')).write_bytes(row)
        hgr_rgb(raw).save(out/(p.stem+'.png'))
        manifest.append({
            'name':p.name,'source':str(p),'packed_bytes':len(packed),
            'decoded_bytes':len(raw),'terminator_offset':used-1,
            'trailing_bytes':len(packed)-used,'output':p.stem+'.hgr'
        })
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print(f'built {len(manifest)} PCK screens in {out}')

if __name__=='__main__': main()
