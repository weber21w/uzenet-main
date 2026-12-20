from pathlib import Path

root=Path(__file__).resolve().parents[1]
core=(root/'videoModeRcProAm/videoModeRcProAmSpiVram.s').read_text()
glue=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()

checks={
    'hot entry receives tile1': 'rcproam_vm_render_scanline_hot:\n    in   r20,SPD_IO' in core,
    'aligned skips early tile2 launch': 'cpse r8,r1\n    out  SPD_IO,r21' in core,
    'one-clock phase compensation': 'WAIT r19,26' in glue,
    'single RAM pool retained': 'rcproam_vm_ram_tiles[RCPROAM_VM_RAM_TILE_STORAGE * RCPROAM_VM_TILE_BYTES]' in (root/'rcproam_spivram_mode.c').read_text(),
}
for name,ok in checks.items():
    print(('PASS' if ok else 'FAIL')+': '+name)
if not all(checks.values()):
    raise SystemExit(1)
