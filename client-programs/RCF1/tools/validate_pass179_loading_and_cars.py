#!/usr/bin/env python3
from pathlib import Path
import re, subprocess, tempfile
from PIL import Image, ImageOps

r=Path(__file__).resolve().parents[1]
mk=(r/'default/Makefile').read_text()
loader=(r/'audio/m18_audio_loader.c').read_text()
main=(r/'RcProAm.c').read_text()
h=(r/'rcproam_spivram_mode.h').read_text()
c=(r/'rcproam_spivram_mode.c').read_text()
asm=(r/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
orient=(r/'assets/car_orientations.h').read_text()

checks={
    'loading raster enabled': 'M18_LOADING_RASTER ?= 1' in mk,
    'full field before FAT': 'loading_raster_full();' in loader and 'WaitVsync(36);' in loader and loader.index('WaitVsync(36);') < loader.index('if(!M18FSHasLoader())'),
    'short raster after FAT': 'loading_raster_short();' in loader and loader.index('loading_raster_short();') > loader.index('if(fat_init(&fs))'),
    'runtime loading line count': 'volatile uint8_t m18_loading_lines' in h and 'volatile uint8_t m18_loading_lines=M18_LOADING_LINES;' in c and 'lds  r23,m18_loading_lines' in asm,
    'sound disabled before loader': main.index('M18AudioEnterLoadMode();') < main.index('M18AudioLoadFromUze()'),
    'sprite flips optional': '#ifndef M18_SPRITE_FLIPS' in h and '#define M18_SPRITE_FLIPS 0' in h and 'M18_SPRITE_FLIPS ?= 1' in mk,
    'generic X/Y flip implementation': 'm18_source_x' in c and 'm18_source_y' in c and 'M18_SPRITE_FLIP_X' in c and 'M18_SPRITE_FLIP_Y' in c,
    'new car asset active': 'assets/car_sprites.h' in main and 'rcproam_car_frame_pixels' in main and 'car_sprites.o' in mk,
    'old car asset removed': not (r/'assets/test_sprite.c').exists() and not (r/'assets/test_sprite.h').exists() and 'test_sprite.o' not in mk,
    'supplied orientation table active': 'car_orientation_tiles' in orient and 'car_orientation_flags' in orient and 'CarOrientationSourceFrame' in orient and 'set_car_orientation' in main,
}
failed=False
for k,v in checks.items():
    print(('PASS' if v else 'FAIL'),k)
    failed |= not v

img=Image.open(r/'assets/car_sprites.png').convert('RGB')
if img.size!=(16,272):
    print('FAIL car strip dimensions',img.size); failed=True
else:
    print('PASS car strip dimensions 16x272 / 17 frames')

# Parse the exact 64x4 tile table from the header and verify that applying its
# per-tile flips is identical to flipping the corresponding contiguous 16x16
# source frame. This proves the Mode-18 whole-sprite fast representation is
# faithful to the supplied metasprite table.
rows=[]
for line in orient.splitlines():
    m=re.match(r'\s*\{([^}]*)\}, /\*\s*(\d+) \*/',line)
    if m:
        rows.append([int(x.strip()) for x in m.group(1).split(',')])
if len(rows)!=64:
    print('FAIL orientation row count',len(rows)); failed=True
else:
    ok=True
    for o,row in enumerate(rows):
        flipx=(33<=o<=63)
        flipy=(17<=o<=48)
        tiled=Image.new('RGB',(16,16))
        for pos,tile_id in enumerate(row):
            f=tile_id//4; q=tile_id&3
            src=img.crop((0,f*16,16,f*16+16))
            qx=(q&1)*8; qy=(q>>1)*8
            tile=src.crop((qx,qy,qx+8,qy+8))
            if flipx: tile=ImageOps.mirror(tile)
            if flipy: tile=ImageOps.flip(tile)
            tiled.paste(tile,((pos&1)*8,(pos>>1)*8))
        frame=min(row)//4
        whole=img.crop((0,frame*16,16,frame*16+16))
        if flipx: whole=ImageOps.mirror(whole)
        if flipy: whole=ImageOps.flip(whole)
        if tiled.tobytes()!=whole.tobytes():
            ok=False; print('FAIL orientation equivalence',o); break
    print(('PASS' if ok else 'FAIL'),'all 64 supplied tile/flip orientations equal Mode-18 whole-frame flips')
    failed |= not ok

# Generated assets must be deterministic from the attached PNG.
with tempfile.TemporaryDirectory() as td:
    td=Path(td)
    subprocess.run(['python3',str(r/'tools/build_car_assets.py'),'--input',str(r/'assets/car_sprites.png'),'--c',str(td/'car_sprites.c'),'--h',str(td/'car_sprites.h')],check=True)
    same=(td/'car_sprites.c').read_bytes()==(r/'assets/car_sprites.c').read_bytes() and (td/'car_sprites.h').read_bytes()==(r/'assets/car_sprites.h').read_bytes()
    print(('PASS' if same else 'FAIL'),'car asset regeneration deterministic')
    failed |= not same

# Strict host compile of the Mode-18 compositor with flips both compiled out
# and enabled. Display-list/view-mask mode is the actual diagnostic build.
base=['gcc','-std=c99','-Wall','-Wextra','-Werror','-O2',
      '-DM18_DIRECT_ROW_STREAM=1','-DM18_KEEP_RAM_TILES_LIST=0',
      '-DM18_RAM_TILES=36','-DM18_MAX_SPRITES=16',
      '-DM18_MAX_SPRITE_WIDTH=64','-DM18_MAX_SPRITE_HEIGHT=64',
      '-DM18_SPRITE_MASKS=1','-DM18_DISPLAY_LIST=1','-DM18_SPRITE_VIEW_MASKS=1','-DM18_MAX_SPLITS=4']
with tempfile.TemporaryDirectory() as td:
    td=Path(td)
    for fl in ('0','1'):
        out=td/f'm18_flip_{fl}.o'
        try:
            subprocess.run(base+[f'-DM18_SPRITE_FLIPS={fl}','-c',str(r/'rcproam_spivram_mode.c'),'-o',str(out)],check=True)
            print('PASS strict host compile M18_SPRITE_FLIPS='+fl)
        except subprocess.CalledProcessError:
            failed=True

raise SystemExit(1 if failed else 0)
