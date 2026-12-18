#!/usr/bin/env python3
from pathlib import Path
r=Path(__file__).resolve().parents[1]
c=(r/'RcProAm.c').read_text()
h=(r/'assets/car_sprites.h').read_text()
a=(r/'assets/car_sprites.c').read_text()
asm=(r/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
checks={
 '36 tile baseline':'#define RCPROAM_VM_RAM_TILES 36' in (r/'rcproam_spivram_mode.h').read_text(),
 'pair lut declared':'rcproam_car_pair_lut[RCPROAM_CAR_PALETTE_COUNT][256]' in h,
 'pair lut defined':'const uint16_t rcproam_car_pair_lut[RCPROAM_CAR_PALETTE_COUNT][256] PROGMEM' in a,
 'pair lookup active':'pgm_read_word(pair_lut+packed)' in c,
 'pair lut selected per car':'const uint16_t *pair_lut=&rcproam_car_pair_lut[car][0];' in c,
 'source row hoisted':'const uint8_t *src_row=&rcproam_car_frame_pixels[0]' in c,
 'pass203 helper removed from C':'RcProAmBlit4bppRunFast' not in c,
 'pass203 helper removed from asm':'RcProAmBlit4bppRunFast' not in asm,
 'fresh vsync retained':'static void WaitFreshVsync(void)' in c and 'ClearVsyncFlag();' in c,
 'four cars retained':'#define TEST_CAR_COUNT 4u' in c,
}
bad=[k for k,v in checks.items() if not v]
for k,v in checks.items(): print(('PASS' if v else 'FAIL'),k)
raise SystemExit(1 if bad else 0)
