from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
main=(root/'RcProAm.c').read_text()
mk=(root/'default/Makefile').read_text()
c=(root/'assets/car_sprites_8bpp.c').read_text()
h=(root/'assets/car_sprites_8bpp.h').read_text()
assert 'rcproam_car_pixels8[car][0]' in main
assert 'rcproam_car_pair_lut' not in main
assert 'RCPROAM_CAR_PACKED_STRIDE' not in main
assert 'car_sprites_8bpp.o' in mk
assert 'rcproam_car_pixels8' in h
# Count direct initializer data bytes only after declaration. Four colors * 17 frames * 256 pixels.
pos=c.index('rcproam_car_pixels8')
vals=re.findall(r'0x[0-9a-fA-F]{2}', c[pos:])
assert len(vals)==4*17*256, len(vals)
# Preserve the proven Pass169 architecture.
assert '#define RCPROAM_VM_RAM_TILES 36' in (root/'rcproam_spivram_mode.h').read_text()
assert 'static void WaitFreshVsync(void)' in main
assert 'ProcessSpritesCustom(cars);' in main
print('PASS: Pass205 four-color 8bpp direct car assets and Pass169 compositor path')
