#!/usr/bin/env python3
"""Author the complete hockey arena on its native pixel grid."""
import argparse,hashlib,json,subprocess,tempfile
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]

def redraw(assets):
    assets=Path(assets)
    reference=assets/'rink-reference.4bpp';palette=assets/'palette.bin'
    if not reference.exists():raise FileNotFoundError('Preserve the original export as rink-reference.4bpp before redrawing.')
    with tempfile.TemporaryDirectory(prefix='nhl-rink-') as temporary:
        tmp=Path(temporary);binary=tmp/'redraw';before=tmp/'before.ppm';after=tmp/'after.ppm'
        subprocess.run(['g++','-std=c++17','-O2',str(ROOT/'tools/redraw_rink.cpp'),'-o',str(binary)],check=True)
        subprocess.run([str(binary),str(reference),str(palette),str(assets/'rink.4bpp'),str(before),str(after)],check=True)
        # File-format conversion only; all pixel drawing occurs in the native-grid compiler.
        Image.open(after).save(assets/'rink-preview.png')
    original=reference.read_bytes();result=(assets/'rink.4bpp').read_bytes()
    assert len(original)==len(result)==32640
    changed=sum((a>>4)!=(b>>4) for a,b in zip(original,result))+sum((a&15)!=(b&15) for a,b in zip(original,result))
    report=dict(world_width=192,world_height=340,packed_bytes=len(result),changed_pixels=changed,
        reference_sha256=hashlib.sha256(original).hexdigest(),rink_sha256=hashlib.sha256(result).hexdigest(),
        palette_sha256=hashlib.sha256(palette.read_bytes()).hexdigest(),
        geometry_source='tools/redraw_rink.cpp',antialiasing=False,dithering=False,
        colors=dict(ice=6,red=4,blue=9,crease=3),
        features=['seating rows and individual spectators','corner aisles and stairs','continuous boards and glass','home and visitor benches','penalty boxes and officials table','sparse connected skate cuts','generic crossed-stick center crest','goal lines','blue lines','center line','faceoff circles and hash marks','faceoff dots','center circle','goal creases','referee crease'],
        preserved=['shared sprite palette','world dimensions and gameplay geometry','bench and penalty-box locations','goal/zone/faceoff coordinates'],
        scope='Complete native-grid arena interpretation: coherent spectators, seating, boards, benches, penalty boxes, clear ice and a generic hockey crest. The preserved downsample guides placement; no runtime drawing cost or physics changes.')
    (assets/'rink-redraw.json').write_text(json.dumps(report,indent=2)+'\n')
    return report

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--assets',type=Path,default=ROOT/'assets');a=p.parse_args();print(json.dumps(redraw(a.assets),indent=2))
if __name__=='__main__':main()
