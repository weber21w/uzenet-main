#!/usr/bin/env python3
"""Build a 280x192 bring-up backdrop from authentic PRAIRIE.IMA records.

Only the upper part is used by the mixed HGR/text test. This is not claimed to
be a byte-for-byte original game screen; every drawn bitmap is original disk
art and the layout approximates the travel/status composition for renderer
bring-up.
"""
from pathlib import Path
import argparse
from mecc_ima_preview import parse_ima, unpack_bitmap, colmajor_to_rowmajor, hgr_rgb

W=40; H=192

def records(path):
    out={}
    for idx,flag,off,rec in parse_ima(path):
        u=unpack_bitmap(rec)
        if u:
            wb,h,col=u
            out[idx]=(wb,h,colmajor_to_rowmajor(wb,h,col))
    return out

def blit(dst,src,wb,h,xb,y0,transparent=False):
    for y in range(h):
        for x in range(wb):
            v=src[y*wb+x]
            if transparent and (v&0x7f)==0:
                continue
            dst[(y0+y)*W+xb+x]=v

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('prairie'); ap.add_argument('output')
    a=ap.parse_args(); r=records(Path(a.prairie)); fb=bytearray(W*H)
    # Full-width authentic grass/horizon strip.
    wb,h,d=r[3]; assert wb==40
    blit(fb,d,wb,h,0,0)
    # Blue mountain and one authentic wagon/ox frame.
    wb,h,d=r[7]; blit(fb,d,wb,h,10,22,True)
    wb,h,d=r[1]; blit(fb,d,wb,h,28,20,True)
    p=Path(a.output); p.parent.mkdir(parents=True,exist_ok=True); p.write_bytes(fb)
    print(f'wrote {p}: {len(fb)} bytes')

if __name__=='__main__': main()
