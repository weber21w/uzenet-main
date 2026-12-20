"""Derive a six-cycle RGB RAM / pixel-pair ROM raster from Mode3.

Only non-scrolling, no-overlay, 28-column operation is supported here.
Per-pair SRAM reads replace RGB LPM reads; all output gaps remain six clocks.
"""
from pathlib import Path

def generate(source,height=160):
    s=Path(source).read_text()
    old='\tclr   r22              ; Fine Y scrolling (line counter within tile row)\n\n\tWAIT  r17,     23'
    assert s.count(old)==1;s=s.replace(old,'\tlds r22,direct_fine_y\n\n\tWAIT r17,22')
    s=s.replace('\tWAIT  r16,     395','\tlds r24,direct_bank_rows\n\tWAIT r16,393',1)
    s=s.replace('\tldi   r16,     TILE_WIDTH ; Tile width in pixels','\tldi   r16,     4 ; Packed ROM row width',1)
    s=s.replace('\tmovw  r16,     XL      ; Tile table','\tmovw  r16,     r6      ; Banked ROM tile table',1)
    s=s.replace('lo8(RAM_TILES_COUNT * TILE_HEIGHT * TILE_WIDTH)','lo8(RAM_TILES_COUNT * 32)',1).replace('hi8(RAM_TILES_COUNT * TILE_HEIGHT * TILE_WIDTH)','hi8(RAM_TILES_COUNT * 32)',1)
    old='\tldi   r16,     lo8(ram_tiles)\n\tldi   r17,     hi8(ram_tiles)';new='\tnop\n\tnop\n'+old;assert s.count(old)==1;s=s.replace(old,new)
    s=s.replace('\tldi   r16,     TILE_HEIGHT * TILE_WIDTH\n\tmov   r14,     r16     ; 14 cycles','\tldi r16,32\n\tmov r14,r16',1)
    start=s.index('\t; Prepare first tile\n');end=s.index('\n#endif',start)
    s=s[:start]+'''
    ; ROM and RAM have32 and64-byte tile strides respectively.
    .global direct_pixel_dispatch
direct_pixel_dispatch:
    mov r17,r8
    cpi r17,154
    brlo .Lhud_not_top
    lds r17,direct_hud_enabled
    tst r17
    breq .Lhud_normal
    rjmp direct_hud_scanline
.Lhud_not_top:
    nop
    nop
    rjmp .Lhud_normal
.Lhud_normal:
    clr r16
    mul r21,r14
    cpi r21,RAM_TILES_COUNT
    brcc .Lfirst_rom
    nop
    nop
    movw ZL,r4
    ldi r16,1
    nop
    rjmp .Lfirst_join
.Lfirst_rom:
    movw ZL,r2
    WAIT r17,5
.Lfirst_join:
    add ZL,r0
    adc ZH,r1
    ldi XH,hi8(direct_pair_lut)
    WAIT r17,14
    clr r17
    sbrs r16,0
    rjmp .+4
    nop
    rjmp ramloop_px0
    rjmp romloop_px0
'''+s[end:]
    old='\tadiw  YL,      VRAM_TILES_H\n\tWAIT  r16,     8';new='''    adiw YL,VRAM_TILES_H
    dec r24
    brne .Lbank_keep
    ldi r16,lo8(direct_background_lower)
    ldi r17,hi8(direct_background_lower)
    movw r6,r16
    rjmp .Lbank_done
.Lbank_keep:
    WAIT r16,4
.Lbank_done:
    nop''';assert s.count(old)==1;s=s.replace(old,new)
    start=s.index('\nromloop:\n');end=s.index(';***********************************\n; Copy a flash tile',start)
    s=s[:start]+'''
; ROM px0..4 precede its branch. The same-ROM tail falls into px0;
; the ROM->RAM tail falls into RAM px0. RAM tails jump to the final
; OUT of either loop using their cheaper raw RGB byte loads.
packed_rom_same:
    nop
    ld r16,X
    out PIXOUT,r16 ; Pixel5
    lpm XL,Z+
    ld r16,X+
    out PIXOUT,r16 ; Pixel6
    add r0,r2
    adc r1,r3
    movw ZL,r0
    ld r16,X
packed_rom_tail:
packed_rom_last:
    out PIXOUT,r16 ; Pixel7
romloop_px0:
    lpm XL,Z+
    ld r16,X+
    out PIXOUT,r16 ; Pixel0
    ld r20,Y+
    nop
    ld r16,X
    out PIXOUT,r16 ; Pixel1
    lpm XL,Z+
    ld r16,X+
    out PIXOUT,r16 ; Pixel2
    mul r20,r14
    cpi r20,RAM_TILES_COUNT
    ld r16,X
    out PIXOUT,r16 ; Pixel3
    lpm XL,Z+
    ld r16,X+
    out PIXOUT,r16 ; Pixel4
    brcc packed_rom_same
    nop
    nop
    ld r16,X
    out PIXOUT,r16 ; Pixel5
    lpm XL,Z+
    ld r16,X+
    out PIXOUT,r16 ; Pixel6
    add r0,r4
    adc r1,r5
    movw ZL,r0
    ld r16,X
packed_ram_tail:
packed_ram_last:
    out PIXOUT,r16 ; Pixel7
ramloop_px0:
    ld XL,Z+
    nop
    ld r16,X+
    out PIXOUT,r16 ; Pixel0
    ld r20,Y+
    nop
    ld r16,X
    out PIXOUT,r16 ; Pixel1
    ld XL,Z+
    nop
    ld r16,X+
    out PIXOUT,r16 ; Pixel2
    mul r20,r14
    cpi r20,RAM_TILES_COUNT
    ld r16,X
    out PIXOUT,r16 ; Pixel3
    ld XL,Z+
    nop
    ld r16,X+
    out PIXOUT,r16 ; Pixel4
    brcs packed_ram_same
    add r0,r2
    nop
    ld r16,X
    out PIXOUT,r16 ; Pixel5
    ld XL,Z+
    adc r1,r3
    ld r16,X+
    out PIXOUT,r16 ; Pixel6
    movw ZL,r0
    ld r16,X
    rjmp packed_rom_last
packed_ram_same:
    add r0,r4
    ld r16,X
    out PIXOUT,r16 ; Pixel5
    ld XL,Z+
    adc r1,r5
    ld r16,X+
    out PIXOUT,r16 ; Pixel6
    movw ZL,r0
    ld r16,X
    rjmp packed_ram_last

'''+s[end:]
    # The ordinary pixel entry remains cycle-identical. The first seven
    # physical lines use four font bytes and no composite RAM tile slots.
    hud = """
.section .text
.global direct_hud_scanline
.global direct_hud_first_pixel
.global direct_hud_left_bits
.global direct_hud_right_bits
.global direct_hud_black_tail
direct_hud_scanline:
    ldi XL,lo8(direct_boot_font_masks+48+160)
    ldi XH,hi8(direct_boot_font_masks+48+160)
    sub XL,r8
    sbc XH,r1
"""
    for i in range(4):
        hud += f"    lds r18,direct_hud_digits+{i}\n    movw ZL,XL\n    add ZL,r18\n    adc ZH,r1\n    lpm r{2+i},Z\n"
    hud += "    mov r18,r2\n    clr r17\n    ldi r16,192\ndirect_hud_first_pixel:\n"
    for pixel in range(8):
        hud += "    out PIXOUT," + ("r16" if pixel<4 else "r17") + "\n"
        hud += "    ldi r21,2\n    WAIT r20,4\n" if pixel==0 else "    WAIT r20,4\n    clr r16\n" if pixel==3 else "    WAIT r20,3\n" if pixel==7 else "    WAIT r20,5\n"
    for side,next_mask in (("left",3),("right",5)):
        hud += f"direct_hud_{side}_bits:\n"
        for pixel in range(8):
            hud += "    lsl r18\n    sbc r16,r16\n"
            if pixel==7:
                hud += f"    mov r18,r{next_mask}\n    nop\n    nop\n"
            hud += "    out PIXOUT,r16\n"
            if pixel<6:
                hud += "    WAIT r20,3\n"
        hud += f"    dec r21\n    brne direct_hud_{side}_bits\n"
        if side=="left":
            hud += """    ldi r21,175
    nop
    nop
.Lhud_middle:
    out PIXOUT,r17
    nop
    nop
    dec r21
    brne .Lhud_middle
    mov r18,r4
    out PIXOUT,r17
    ldi r21,2
    nop
    nop
"""
        else:
            hud += "    WAIT r20,3\n"
    for pixel in range(8):
        hud += "    out PIXOUT," + ("r17" if pixel<4 else "r16") + "\n"
        hud += "    WAIT r20,4\n    ldi r16,7\n" if pixel==3 else "    WAIT r20,5\n"
    hud += "direct_hud_black_tail:\n    out PIXOUT,r17\n    WAIT r20,3\n    rjmp direct_hud_black_tail\n"
    s += hud
    s=s.replace('cpi r17,154',f'cpi r17,{height-6}').replace('direct_boot_font_masks+48+160',f'direct_boot_font_masks+48+{height}')
    return s
