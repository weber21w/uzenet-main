from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
main=(root/'RcProAm.c').read_text()
c=(root/'assets/car_sprites_8bpp.c').read_text()
h=(root/'assets/car_sprites_8bpp.h').read_text()
assert 'rcproam_car_pixels8[0]' in main
assert 'rcproam_car_pixels8[car]' not in main
assert 'RCPROAM_CAR_PALETTE_COUNT' not in h
assert 'rcproam_car_pixels8[RCPROAM_CAR_FRAME_COUNT]' in h
pos=c.index('rcproam_car_pixels8')
vals=re.findall(r'0x[0-9a-fA-F]{2}', c[pos:])
assert len(vals)==17*256, len(vals)
assert '#define RCPROAM_VM_RAM_TILES 36' in (root/'rcproam_spivram_mode.h').read_text()
assert 'ProcessSpritesCustom(cars);' in main
assert 'static void WaitFreshVsync(void)' in main
print('PASS: Pass211 one-color 8bpp cars keep Pass169/205 runtime path and 36-tile pool')
