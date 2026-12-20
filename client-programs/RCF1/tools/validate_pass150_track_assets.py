#!/usr/bin/env python3
from pathlib import Path
import re, sys
root=Path(__file__).resolve().parents[1]
asset_c=(root/'assets/track_assets.c').read_text()
asset_h=(root/'assets/track_assets.h').read_text()
main=(root/'RcProAm.c').read_text()
asm=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
mk=(root/'default/Makefile').read_text()

def values(name):
    m=re.search(rf'{name}[^=]*=\s*\{{(.*?)\}};',asset_c,re.S)
    if not m: raise SystemExit(f'FAIL: missing {name}')
    return [int(x,16) for x in re.findall(r'0x([0-9a-fA-F]{2})',m.group(1))]

tiles=values('rcproam_track_tiles')
tmap=values('rcproam_track_map')
checks=[
    ('128x128 header geometry', '#define RCPROAM_TRACK_W_TILES 128u' in asset_h and '#define RCPROAM_TRACK_H_TILES 128u' in asset_h),
    ('195 unique tile declaration', '#define RCPROAM_TRACK_TILE_COUNT 195u' in asset_h),
    ('195*64 tile bytes', len(tiles)==195*64),
    ('128*128 map bytes', len(tmap)==128*128),
    ('all map IDs fit tile set', bool(tmap) and max(tmap)<195),
    ('map uses the shared flash atlas', bool(tmap) and len(set(tmap))<=195),
    # Pass224: the map is no longer copied from flash; the loader copies it
    # from RCPROAM.UZE to SPI RAM 0x000000 (see validate_pass225_ai_contact).
    ('loader copies the complete map catalog to SPI RAM', 'load_dst=RCP_TRACK_SPI;' in (root/'audio/m18_audio_loader_simple.c').read_text()),
    ('main uses track graphics', 'rcproam_track_tiles' in main and ('publish_track_fine_camera' in main or 'publish_track_sprite_camera' in main or 'prepare_track_camera' in main)),
    ('camera bounds use track geometry', 'TRACK_MAP_W*8u-RCPROAM_VM_VISIBLE_W_PX' in main and 'TRACK_MAP_H*8u-RCPROAM_VM_VISIBLE_H_PX' in main),
    ('active raster uses 128-cell row stride', 'ldi  r18,128' in asm),
    ('asset object linked', 'track_assets.o' in mk),
]
failed=False
for name,ok in checks:
    print(('PASS' if ok else 'FAIL')+': '+name)
    failed |= not ok
if failed: sys.exit(1)
print(f'PASS: tile graphics={len(tiles)} bytes, map={len(tmap)} bytes, IDs=0..{max(tmap)}')
