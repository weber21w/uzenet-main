#!/usr/bin/env python3
"""Render six focused host physics/SPI-compositor fixtures using actual ROM art."""
import ctypes as C
from pathlib import Path
import subprocess
import tempfile
from PIL import Image, ImageDraw

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'docs/previews/iteration51_pocket_entries.gif'
with tempfile.TemporaryDirectory(prefix='uze8ball-pocket-preview-') as temporary:
    library=Path(temporary)/'preview.so'
    subprocess.run(['cc','-shared','-fPIC','-O2','-std=gnu99','-I'+str(ROOT/'tools/host_stub'),'-I'+str(ROOT),
        '-DPOOL_SPI_BITMAP=1','-DPOOL_COMPACT_MODE13=1','-DPOOL_ROM_ONLY_BALL_RENDERER=1',
        '-DPOOL_USE_INTERNAL_STRIPE_ATLAS=0','-DPOOL_SMALL_BALL_ASSETS=1','-DPOOL_LOW_FLICKER_BALLS=1',
        '-DPOOL_TILE_BASE=128','-DPOOL_BALL_AZ_FRAMES=8','-DPOOL_BALL_TILT_FRAMES=4',
        '-DSCROLLING=0','-DPOOL_DRAW_CUE_STICK=1','-DPOOL_NO_AUDIO=1',
        *[str(ROOT/s)for s in ['tools/preview_pocket_entries.c','uze_billiards.c','pool_table.c',
            'mode13_ball_assets.c','mode13_palette.c','pool_math_tables.c']],'-o',str(library)],check=True)
    lib=C.CDLL(str(library));lib.PreviewReset.argtypes=[C.c_uint8];lib.PreviewPixels.argtypes=[C.c_void_p]
    palette=bytes((C.c_uint8*15).in_dll(lib,'PoolMode13Palette'))
    rgb=[channel for v in palette for channel in [round((v&7)*255/7),round(((v>>3)&7)*255/7),(v>>6)*85]]
    pixels=(C.c_uint8*(192*136))();scenes=[]
    for pocket in [0,2,1,4,3,5]:
        lib.PreviewReset(pocket);frames=[]
        for tick in range(50):
            lib.PreviewPixels(pixels);im=Image.frombytes('P',(192,136),bytes(pixels));im.putpalette(rgb+[0]*(768-len(rgb)))
            x=0 if pocket in(0,4)else(80 if pocket in(2,3)else 160);y=32 if pocket in(0,1,2)else 96
            frames.append(im.convert('RGB').crop((x,y,x+32,y+32)).resize((160,160),Image.Resampling.NEAREST))
            lib.PreviewStep()
        scenes.append(frames)
    frames=[];labels=['Top left','Top middle','Top right','Bottom left','Bottom middle','Bottom right']
    for tick in range(50):
        canvas=Image.new('RGB',(480,386),'#151b24');draw=ImageDraw.Draw(canvas)
        draw.text((8,5),'HOST PHYSICS + SPI COMPOSITOR / ACTUAL GAME ART',fill='white')
        for i,scene in enumerate(scenes):
            x=i%3*160;y=24+i//3*181;canvas.paste(scene[tick],(x,y));draw.text((x+5,y+163),labels[i],fill='white')
        frames.append(canvas)
    OUT.parent.mkdir(exist_ok=True,parents=True)
    frames[0].save(OUT,save_all=True,append_images=frames[1:],duration=45,loop=0,optimize=False)
    print(OUT)
