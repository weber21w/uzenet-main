#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
app=(root/'RcProAm.c').read_text()
modeh=(root/'rcproam_spivram_mode.h').read_text()
modec=(root/'rcproam_spivram_mode.c').read_text()
mk=(root/'default/Makefile').read_text()
gen=(root/'tools/build_car_assets.py').read_text()
hdr=(root/'assets/car_sprites.h').read_text()
assets=(root/'assets/car_sprites.c').read_text()
checks={
 'palette mode enabled':'M18_SPRITE_PALETTES ?= 1' in mk and '-DM18_SPRITE_PALETTES=$(M18_SPRITE_PALETTES)' in mk,
 'generic sprite palette pointer':'const uint8_t *palette;' in modeh,
 'MegaBomber packed fetch':'m18_palette_pixel' in modec and '(uint8_t)(b>>4)' in modec and '(uint8_t)(b&0x0fu)' in modec,
 'packed frame size':'#define RCPROAM_CAR_FRAME_BYTES 128u' in hdr and '#define RCPROAM_CAR_PACKED_STRIDE 8u' in hdr,
 'four palettes declared':'#define RCPROAM_CAR_PALETTE_COUNT 4u' in hdr and 'rcproam_car_palettes' in assets,
 'red car assigned':'RCPROAM_CAR_PALETTE_RED' in app,
 'green car assigned':'RCPROAM_CAR_PALETTE_GREEN' in app,
 'blue palette retained':'RCPROAM_CAR_PALETTE_BLUE' in hdr and 'RCPROAM_CAR_PALETTE_BLUE' in gen,
 'white palette retained':'RCPROAM_CAR_PALETTE_WHITE' in hdr and 'RCPROAM_CAR_PALETTE_WHITE' in gen,
 'source palette index zero transparent':'idx = 0' in gen and 'high nibble first' in modeh,
 'Pass195 guard retained':'m18_loading_raster=1u;' in app and 'm18_loading_raster=0u;' in app,
}
failed=[k for k,v in checks.items() if not v]
for k,v in checks.items(): print(('PASS ' if v else 'FAIL ')+k)
if failed: raise SystemExit(1)
