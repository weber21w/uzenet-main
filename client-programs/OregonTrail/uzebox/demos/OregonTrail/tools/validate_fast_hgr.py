#!/usr/bin/env python3
"""Compare the fast per-byte HGR renderer against exact cross-byte adjacency."""
from pathlib import Path
import argparse, json, sys
sys.path.insert(0,str(Path(__file__).parent))
import a2hgr_tool as hgr

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('asset_dir',nargs='?',default='data/generated/landmarks')
    ap.add_argument('--out',default='tests/original_images/landmarks/fast_renderer_validation.json')
    a=ap.parse_args(); root=Path(a.asset_dir)
    rows=[]
    for p in sorted(root.glob('L*.hgr'),key=lambda p:int(p.stem[1:])):
        d=p.read_bytes(); exact=hgr.render_rgb(d,True); fast=hgr.render_rgb(d,False)
        diff=sum(exact[i:i+3]!=fast[i:i+3] for i in range(0,len(exact),3))
        rows.append({'scene':p.stem,'different_pixels':diff,'total_pixels':280*192,'percent':diff*100/(280*192)})
    Path(a.out).parent.mkdir(parents=True,exist_ok=True)
    Path(a.out).write_text(json.dumps(rows,indent=2)+'\n')
    for r in rows: print(f"{r['scene']}: {r['percent']:.2f}%")
if __name__=='__main__':main()
