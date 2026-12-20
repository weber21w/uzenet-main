from pathlib import Path
root=Path(__file__).resolve().parents[1]
c=(root/'RcProAm.c').read_text()
a=(root/'videoModeRcProAm'/'videoModeRcProAmSpiVramKernelGlue.s').read_text()
checks={
 'block compositor selected':('Pass160 sprite compositor' in c or 'Pass160 block compositor' in c),
 '64-byte PROGMEM background copy':'memcpy_P(dst,&rcproam_track_tiles' in c,
 'opaque run fast path':'mask==0xffu' in c and 'sprite_copy_run' in c,
 'partial masks only fallback':'while(b<8u)' in c,
 'row-major rectangle retained':'rcproam_vm_ram_tile_cell[ri]' in c and 'rcproam_vm_ram_tile_used=ri' in c,
 'visible timing unchanged':('WAIT r19,27' in a or 'WAIT r19,26' in a) and 'call rcproam_vm_render_scanline_hot' in a,
}
failed=False
for n,ok in checks.items():
 print(('PASS ' if ok else 'FAIL ')+n)
 failed |= not ok
raise SystemExit(1 if failed else 0)
