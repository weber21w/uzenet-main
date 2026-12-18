from pathlib import Path
root=Path(__file__).resolve().parents[1]
g=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
m=(root/'default/Makefile').read_text()
checks={
    '240px diagnostic defaults on': 'RCPROAM_DIAG_240 ?= 1' in m,
    '240px define reaches assembler': '-DRCPROAM_DIAG_240=$(RCPROAM_DIAG_240)' in m,
    '128px fallback target exists': 'control128:' in m,
    '240px renderer exists': '.Lrcp_render_solid_240:' in g,
    '240 pixels loaded': 'ldi  r18,240' in g,
    '15-cycle first-pixel phase pad': '.rept 15' in g,
    'six-cycle pixel body': 'out  PIXOUT,r16\n    nop\n    nop\n    dec  r18\n    brne .Lrcp_solid_240_loop\n    nop' in g,
    'post wait reduced by 32': 'WAIT r19,36 - CENTER_ADJUSTMENT' in g,
    'pass137 wait retained as fallback': 'WAIT r19,68 - CENTER_ADJUSTMENT' in g,
}
# Independent arithmetic for the two call-to-return paths.
mode23_setup=14
mode23_loop=15*88+87
mode23_tail=10
mode23_call=3+mode23_setup+mode23_loop+mode23_tail
solid_setup=17
solid_pixels=240*6
solid_tail=6
solid_call=3+solid_setup+solid_pixels+solid_tail
checks['mode23 reference arithmetic is 1434'] = mode23_call==1434
checks['solid raster arithmetic is 1466'] = solid_call==1466
checks['renderer delta is exactly 32'] = solid_call-mode23_call==32
failed=[]
for k,v in checks.items():
    print(('PASS ' if v else 'FAIL ')+k)
    if not v: failed.append(k)
print(f'Mode23 call-to-return: {mode23_call} cycles')
print(f'240x6 call-to-return:    {solid_call} cycles')
print(f'delta:                   {solid_call-mode23_call} cycles')
if failed: raise SystemExit(1)
print(f'PASS {len(checks)} pass138 240px-control checks')
