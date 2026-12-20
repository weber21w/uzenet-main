from pathlib import Path
root=Path(__file__).resolve().parents[1]
c=(root/'RcProAm.c').read_text()
m=(root/'rcproam_spivram_mode.c').read_text()
h=(root/'rcproam_spivram_mode.h').read_text()
mk=(root/'default'/'Makefile').read_text()
a=(root/'videoModeRcProAm'/'videoModeRcProAmSpiVramKernelGlue.s').read_text()
checks={
 'optimized compositor': (('One-pass composite' in c and 'init_ram_tile_background' not in c) or (('Pass160 sprite compositor' in c or 'Pass160 block compositor' in c) and 'memcpy_P' in c and 'sprite_copy_run' in c)),
 'direct row-major allocation': 'rcproam_vm_ram_tile_cell[ri]' in c and 'rcproam_vm_ram_tile_used=ri' in c,
 'sprite row range publication': 'rcproam_vm_overlay_first_row=first_row' in c and 'rcproam_vm_overlay_row_count=' in c,
 'overlay range globals': 'rcproam_vm_overlay_first_row' in h and 'rcproam_vm_overlay_row_count' in h,
 'sparse hot-row builder': 'if(row<first || row>=last)' in m and 'straight ROM path' in m,
 'pure rows skip override parse': 'd[RCPROAM_VM_HOT_COMBO]=0' in m,
 'targeted O2': 'HOT_CFLAGS = $(filter-out -Os,$(CFLAGS)) -O2' in mk,
 'hot objects use O2': mk.count('$(HOT_CFLAGS) -c $< -o $@') >= 3,
 'visible renderer unchanged marker': 'call rcproam_vm_render_scanline_hot' in a and ('WAIT r19,27' in a or 'WAIT r19,26' in a),
}
failed=False
for name,ok in checks.items():
    print(('PASS ' if ok else 'FAIL ')+name)
    failed |= not ok
raise SystemExit(1 if failed else 0)
