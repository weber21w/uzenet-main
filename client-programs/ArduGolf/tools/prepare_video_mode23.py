#!/usr/bin/env python3
"""Generate a native-page Mode 23 front buffer, without changing shared kernel files.

Pixel output cadence and the eleven-cycle row/repeat update are unchanged.
Foreground Display becomes a byte copy rather than a bit transpose.
"""
from pathlib import Path
import sys

kernel, output = map(Path, sys.argv[1:])
source = (kernel / 'videoMode23/videoMode23.s').read_text()
old_advance = source[source.index('\t; repeat each row VM23_LINE_REPEAT times'):
                     source.index('\n\tinc r20', source.index('\t; repeat each row VM23_LINE_REPEAT times'))]
advance = '''    ; Eleven cycles on every path, as in the original row update.
    dec r21
    breq ag_vm23_advance_row
    lpm
    lpm
    nop
    rjmp ag_vm23_row_ready
ag_vm23_advance_row:
    mov r21,r22
    lsl r17
    brcs ag_vm23_advance_page
    lpm
    rjmp ag_vm23_row_ready
ag_vm23_advance_page:
    ldi r17,1
    subi YL,0x80
    sbci YH,0xff
    nop
ag_vm23_row_ready:
'''
source = source.replace(old_advance, advance)
old_stride = '\tldi r24,VM23_STRIDE\t\t; bytes per row (16)'
if source.count(old_stride) != 1:
    raise SystemExit('Mode 23 row setup changed; review adaptation')
source = source.replace(old_stride, '\tldi r17,1\t\t; current native-page bit mask')
begin = source.index('render_row:\n')
end = source.index('.section .text.Display', begin)
row = '''render_row:
    movw r2,YL
    ldi r18,16
    lds r14,fg_color
    lds r15,bg_color
    ; One less setup cycle offsets the extra AND before the first pixel.
    lpm
    rjmp .
    ld r16,Y+
ag_vm23_pixel_group:
    .rept 7
    and r16,r17
    mov r0,r14
    brne 1f
    mov r0,r15
1:  out _SFR_IO_ADDR(DATA_PORT),r0
    ld r16,Y+
    lpm
    nop
    .endr
    and r16,r17
    mov r0,r14
    brne 1f
    mov r0,r15
1:  out _SFR_IO_ADDR(DATA_PORT),r0
    ld r16,Y+
    dec r18
    breq ag_vm23_row_done
    rjmp ag_vm23_pixel_group
ag_vm23_row_done:
    ; Preserve the original final-pixel-to-black interval, including LPM.
    nop
    lpm
    clr r0
    out _SFR_IO_ADDR(DATA_PORT),r0
    movw YL,r2
    ret

'''
source = source[:begin] + row + source[end:]
begin = source.index('.section .text.Display')
end = source.index('.section .text.ClearVram', begin)
display = '''.section .text.Display
Display:
ArduboyDisplay:
    ldi XL,lo8(sBuffer)
    ldi XH,hi8(sBuffer)
    ldi ZL,lo8(front_buffer)
    ldi ZH,hi8(front_buffer)
    ldi r19,128
    lds r20,invert_flag
    tst r20
    brne ag_vm23_copy_inverted
ag_vm23_copy:
    .rept 8
    ld r18,X+
    st Z+,r18
    .endr
    dec r19
    brne ag_vm23_copy
    ret
ag_vm23_copy_inverted:
    ldi r20,255
ag_vm23_invert_loop:
    .rept 8
    ld r18,X+
    eor r18,r20
    st Z+,r18
    .endr
    dec r19
    brne ag_vm23_invert_loop
    ret

'''
source = source[:begin] + display + source[end:]
source = source.replace('#include "gfx.inc"', '#include "videoMode23/gfx.inc"')
core = (kernel / 'uzeboxVideoEngineCore.s').read_text()
if core.count('#include VMODE_ASM_SOURCE') != 1:
    raise SystemExit('Video engine mode include changed; review adaptation')
core = core.replace('#include VMODE_ASM_SOURCE', '#include "videoMode23.local.s"')
output.mkdir(parents=True, exist_ok=True)
(output / 'videoMode23.local.s').write_text(source)
(output / 'uzeboxVideoEngineCore.local.S').write_text(core)
