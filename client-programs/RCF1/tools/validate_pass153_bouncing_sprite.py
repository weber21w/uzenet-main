#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
asm=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
c=(root/'RcProAm.c').read_text()
checks=[
 ('absolute hot renderer CALL', 'call rcproam_vm_render_scanline_hot' in asm and 'rcall rcproam_vm_render_scanline_hot' not in asm),
 ('renderer entry timing compensated', ('WAIT r19,27' in asm or 'WAIT r19,26' in asm)),
 ('screen-space X bound', 'TEST_SPRITE_MAX_X' in c and 'RCPROAM_VM_VISIBLE_W_PX-RCPROAM_TEST_SPRITE_W' in c),
 ('screen-space Y bound', 'TEST_SPRITE_MAX_Y' in c and 'RCPROAM_VM_VISIBLE_H_PX-RCPROAM_TEST_SPRITE_H' in c),
 ('four signed bounce velocities', 'TEST_CAR_COUNT 4u' in c and 'int8_t dx;' in c and 'int8_t dy;' in c),
 ('publish cars every frame', 'publish_track_sprite_camera(camera_x,camera_y,cars);' in c),
]
for name,ok in checks:
    print(('PASS' if ok else 'FAIL')+': '+name)
if not all(ok for _,ok in checks): raise SystemExit(1)
print(f'PASS153/155: {len(checks)} checks passed')
