#!/usr/bin/env python3
"""Preview all new rolling poses through the actual SPI bitmap compositor."""
import ctypes as C
from pathlib import Path
import subprocess
import tempfile
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'docs/previews'
FLAGS = ['-DPOOL_SPI_BITMAP=1','-DPOOL_COMPACT_MODE13=1','-DPOOL_ROM_ONLY_BALL_RENDERER=1',
         '-DPOOL_USE_INTERNAL_STRIPE_ATLAS=0','-DPOOL_SMALL_BALL_ASSETS=1','-DPOOL_LOW_FLICKER_BALLS=1',
         '-DPOOL_TILE_BASE=128','-DPOOL_BALL_AZ_FRAMES=8','-DPOOL_BALL_TILT_FRAMES=4',
         '-DSCROLLING=0','-DPOOL_DRAW_CUE_STICK=1','-DPOOL_NO_AUDIO=1']


def render(temp, assets, name):
    library = temp / (name + '.so')
    subprocess.run(['cc','-shared','-fPIC','-O2','-std=gnu99','-I'+str(ROOT/'tools/host_stub'),
                    '-I'+str(ROOT),*FLAGS,str(ROOT/'tools/preview_ball_identity.c'),str(assets),
                    *[str(ROOT/f) for f in ['uze_billiards.c','pool_table.c','mode13_palette.c','pool_math_tables.c']],
                    '-o',str(library)],check=True)
    lib=C.CDLL(str(library));lib.PreviewIdentity.argtypes=[C.c_uint8];lib.PreviewPixels.argtypes=[C.c_void_p]
    lib.Pool_RenderInit()
    palette=bytes((C.c_uint8*15).in_dll(lib,'PoolMode13Palette'))
    rgb=[c for v in palette for c in [round((v&7)*255/7),round(((v>>3)&7)*255/7),(v>>6)*85]]
    pixels=(C.c_uint8*(192*136))();frames=[]
    for pose in range(8):
        lib.PreviewIdentity(pose);lib.PreviewPixels(pixels)
        im=Image.frombytes('P',(192,136),bytes(pixels));im.putpalette(rgb+[0]*(768-len(rgb)))
        frames.append(im.convert('RGB').resize((576,408),Image.Resampling.NEAREST))
    return frames


def main():
    with tempfile.TemporaryDirectory(prefix='uze8ball-identity-') as t:
        temp=Path(t);frames=render(temp,ROOT/'mode13_ball_assets.c','new')
        OUT.mkdir(exist_ok=True)
        frames[0].save(OUT/'iteration52_ball_identity.png')
        frames[0].save(OUT/'iteration52_ball_identity.gif',save_all=True,append_images=frames[1:],duration=350,loop=0)
        before=ROOT/'default/readability-before/mode13_ball_banks_net.inc'
        if before.exists():
            source=temp/'before.c'
            source.write_text((ROOT/'mode13_ball_assets.c').read_text().replace(
                '#include "mode13_ball_banks_net.inc"','#include "'+str(before)+'"'))
            old=render(temp,source,'old');comparisons=[]
            for a,b in zip(old,frames):
                canvas=Image.new('RGB',(1152,436),'#151b24');draw=ImageDraw.Draw(canvas)
                draw.text((8,8),'BEFORE',fill='white');draw.text((584,8),'AFTER / WHITE CAPS IN EVERY POSE',fill='white')
                canvas.paste(a,(0,28));canvas.paste(b,(576,28));comparisons.append(canvas)
            comparisons[0].save(OUT/'iteration52_ball_comparison.png')
            comparisons[0].save(OUT/'iteration52_ball_comparison.gif',save_all=True,
                                append_images=comparisons[1:],duration=350,loop=0)
        print(OUT/'iteration52_ball_identity.png')


if __name__ == '__main__':main()
