#!/usr/bin/env python3
"""Preview the table finish and verify its original well/cloth masks."""
import ctypes as C
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
from PIL import Image, ImageDraw
from render_ball_identity import FLAGS, ROOT

OUT=ROOT/'docs/previews'


def render(temp,folder,name):
    library=temp/(name+'.so')
    subprocess.run(['cc','-shared','-fPIC','-O2','-std=gnu99','-I'+str(ROOT/'tools/host_stub'),
        '-I'+str(ROOT),*FLAGS,str(ROOT/'tools/preview_table_art.c'),str(folder/'pool_table.c'),
        str(folder/'mode13_palette.c'),*[str(ROOT/f) for f in ['uze_billiards.c','mode13_ball_assets.c','pool_math_tables.c']],
        '-o',str(library)],check=True)
    lib=C.CDLL(str(library));lib.PreviewTable.argtypes=[C.c_uint8];lib.PreviewPixels.argtypes=[C.c_void_p]
    palette=bytes((C.c_uint8*15).in_dll(lib,'PoolMode13Palette'))
    rgb=[c for v in palette for c in [round((v&7)*255/7),round(((v>>3)&7)*255/7),(v>>6)*85]]
    lib.Pool_RenderInit();pixels=(C.c_uint8*(192*136))();frames=[];indices=[]
    for occupied in (0,1):
        lib.PreviewTable(occupied);lib.PreviewPixels(pixels);indices.append(bytes(pixels))
        im=Image.frombytes('P',(192,136),bytes(pixels));im.putpalette(rgb+[0]*(768-len(rgb)))
        frames.append(im.convert('RGB').crop((0,32,192,128)))
    return frames,indices,palette


def main():
    with tempfile.TemporaryDirectory(prefix='uze8ball-table-art-') as t:
        temp=Path(t);new,indices,palette=render(temp,ROOT,'new')
        # The preserved Mode 13 branch is the original table/palette. Compile
        # those two translation units with that branch for a portable baseline.
        legacy=temp/'legacy';legacy.mkdir()
        for name in ('pool_table.c','mode13_palette.c'):
            (legacy/name).write_text('#undef POOL_SPI_BITMAP\n#define POOL_SPI_BITMAP 0\n'+(ROOT/name).read_text())
        old,old_indices,old_palette=render(temp,legacy,'old')
        mask=bytes(v==0 for v in indices[0])
        assert mask==bytes(v==0 for v in old_indices[0]),'Pocket well geometry moved'
        def playing_surface(pixels):
            return bytes(v in (2,3) and 8<=i%192<184 and 40<=i//192<120
                         for i,v in enumerate(pixels))
        assert playing_surface(indices[0])==playing_surface(old_indices[0]), 'Playing-surface footprint moved'
        assert palette[8:]==old_palette[8:] and palette[1]==old_palette[1], 'Ball/HUD colours changed'
        OUT.mkdir(exist_ok=True)
        for i,label in enumerate(('empty','racked')):
            canvas=Image.new('RGB',(1152,320),'#151b24');draw=ImageDraw.Draw(canvas)
            draw.text((8,10),'BEFORE',fill='white');draw.text((584,10),'AFTER / ACTUAL SPI COMPOSITOR',fill='white')
            canvas.paste(old[i].resize((576,288),Image.Resampling.NEAREST),(0,32))
            canvas.paste(new[i].resize((576,288),Image.Resampling.NEAREST),(576,32))
            canvas.save(OUT/f'iteration53_table_{label}_comparison.png')
            new[i].resize((768,384),Image.Resampling.NEAREST).save(OUT/f'iteration53_table_{label}.png')
        report=dict(passed=True,host_fixture=True,well_mask_unchanged=True,
                    well_mask_sha256=hashlib.sha256(mask).hexdigest(),cloth_footprint_unchanged=True,
                    ball_palette_unchanged=True,palette_bbgggrrr=list(palette)+[0],rendered_table_pixels=192*96)
        (ROOT/'docs/validation/iteration53_art.json').write_text(json.dumps(report,indent=2)+'\n')
        (ROOT/'docs/validation/iteration53_palette.json').write_text(json.dumps(list(palette)+[0])+'\n')
        print(json.dumps(report))


if __name__=='__main__':main()
