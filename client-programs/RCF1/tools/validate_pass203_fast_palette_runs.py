from pathlib import Path
root=Path(__file__).resolve().parents[1]
c=(root/'RcProAm.c').read_text()
a=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
checks={
 'Pass169 custom compositor retained':'static void ProcessSpritesCustom' in c and 'M18ProcessSprites' not in c,
 '36 tile requirement retained':'TEST_CAR_COUNT*9u' in c,
 'four palette bases direct':'const uint8_t *palette=&rcproam_car_palettes[car][0];' in c,
 'source row hoisted':'const uint8_t *src_row=&rcproam_car_frame_pixels[0][' in c,
 'fast helper declared':'extern void RcProAmBlit4bppRunFast' in c,
 'fast helper called':'RcProAmBlit4bppRunFast(dst,src_row,palette,sx,n);' in c,
 'fast helper exported':'.global RcProAmBlit4bppRunFast' in a and 'RcProAmBlit4bppRunFast:' in a,
 'pair body one packed load':'One packed LPM yields two palette indices' in a,
 'fresh vsync retained':'static void WaitFreshVsync(void)' in c,
}
for name,ok in checks.items():
 print(('PASS' if ok else 'FAIL')+': '+name)
if not all(checks.values()): raise SystemExit(1)
