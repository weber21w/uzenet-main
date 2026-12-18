#!/usr/bin/env python3
"""Six-clock analysis raster: solid colours or SD-loaded reusable RAM glyphs."""
from pathlib import Path
R=Path(__file__).resolve().parents[1]
s=(R/'videoModeRcProAm/videoModeRcProAmSpiVram.s').read_text()
ram=s[s.index('.La_ram_p0:'):s.index('/* ===================================================================== */\n/* Fine-X setup.')]
ram=ram.replace('.La_','.Lanalysis_')
ram=ram.replace('ld   r18,Y+                  /* successor gap */\n    nop','mov  r18,r20\n    andi r18,128\n    subi r18,128')
ram=ram.replace('ld   r19,Y+                  /* successor RAM index */\n    nop','mov  r19,r20\n    andi r19,127\n    nop')
code='''/* Generated: solid IDs 0..5; reusable RAM tile IDs 128..159. */
.global rcproam_vm_analysis_rom_target
rcproam_vm_analysis_rom_target:
    ldi  r23,28
    mov  r12,r16
    rjmp .Lanalysis_fill_p0
.global rcproam_vm_analysis_ram_target
rcproam_vm_analysis_ram_target:
    ldi  r23,28
    movw XL,r26
    rjmp .Lanalysis_ram_p0
.Lanalysis_ram_to_rom_p5:
    out  PIXOUT,r16
    ld   r16,X+
    ldi  ZL,lo8(rcp_results_tiles)
    ldi  ZH,hi8(rcp_results_tiles)
    add  ZL,r20
.Lanalysis_ram_to_rom_p6:
    out  PIXOUT,r16
    ld   r16,X+
    lpm  r12,Z
.Lanalysis_ram_to_rom_p7:
    out  PIXOUT,r16
    mov  r16,r12
    dec  r23
    nop
    brne .Lanalysis_fill_p0
    nop
    rjmp .Lscanline_done
.Lanalysis_fill_p0:
    out  PIXOUT,r16
    mov  r16,r12
    in   r20,SPD_IO
    out  SPD_IO,r21
    nop
    nop
.Lanalysis_fill_p1:
    out  PIXOUT,r16
    mov  r16,r12
    bst  r20,7
    andi r20,127
    ldi  ZL,lo8(rcp_results_tiles)
    ldi  ZH,hi8(rcp_results_tiles)
.Lanalysis_fill_p2:
    out  PIXOUT,r16
    mov  r16,r12
    mul  r20,r22
    add  ZL,r20
    adc  ZH,r24
.Lanalysis_fill_p3:
    out  PIXOUT,r16
    mov  r16,r12
    lpm  r10,Z
    nop
.Lanalysis_fill_p4:
    out  PIXOUT,r16
    mov  r16,r12
    brts .Lanalysis_fill_to_ram_pad
    nop
    nop
    nop
.Lanalysis_fill_to_fill_p5:
    out  PIXOUT,r16
    mov  r16,r12
    nop
    nop
    nop
    nop
.Lanalysis_fill_to_fill_p6:
    out  PIXOUT,r16
    mov  r16,r12
    mov  r12,r10
    dec  r23
    nop
    nop
.Lanalysis_fill_to_fill_p7:
    out  PIXOUT,r16
    mov  r16,r12
    nop
    nop
    brne .Lanalysis_fill_p0
    nop
    rjmp .Lscanline_done
.Lanalysis_fill_to_ram_pad:
    nop
    nop
.Lanalysis_fill_to_ram_p5:
    out  PIXOUT,r16
    mov  r16,r12
    movw XL,r4
    add  XL,r0
    nop
    nop
.Lanalysis_fill_to_ram_p6:
    out  PIXOUT,r16
    mov  r16,r12
    adc  XH,r1
    dec  r23
    nop
    nop
.Lanalysis_fill_to_ram_p7:
    out  PIXOUT,r16
    ld   r16,X+
    breq .Lanalysis_fill_to_ram_done
    rjmp .Lanalysis_ram_p0
.Lanalysis_fill_to_ram_done:
    nop
    rjmp .Lscanline_done
'''
(R/'videoModeRcProAm/results_raster.inc').write_text(code+ram)
