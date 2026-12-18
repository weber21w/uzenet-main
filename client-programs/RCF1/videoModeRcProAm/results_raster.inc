/* Generated: solid IDs 0..5; reusable RAM tile IDs 128..159. */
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
.Lanalysis_ram_p0:
    out  PIXOUT,r16
    ld   r16,X+
    in   r20,SPD_IO
    out  SPD_IO,r21
    nop
.Lanalysis_ram_p1:
    out  PIXOUT,r16
    ld   r16,X+
    mov  r18,r20
    andi r18,128
    subi r18,128
.Lanalysis_ram_p2:
    out  PIXOUT,r16
    ld   r16,X+
    mov  r19,r20
    andi r19,127
    nop
.Lanalysis_ram_p3:
    out  PIXOUT,r16
    ld   r16,X+
    mul  r19,r22
    movw r12,r0                  /* successor RAM offset */
.Lanalysis_ram_p4:
    out  PIXOUT,r16
    ld   r16,X+
    /* Balanced three-cycle selector.  Do NOT compare against r1 here:
     * MUL above leaves index*64 high in r1, so r1 stops being zero at RAM
     * tile index 4 (4*64 = 0x0100).  r24 is the outer-shell zero constant,
     * cleared before the first line and again after every line.  Using it
     * keeps adjacent RAM->RAM chains valid for every configured RAM tile. */
    /* Pass221: r24 is again a guaranteed zero here: the fused raster
     * keeps its hot-row pointer in r24:r25, so the hot entry pushes r24 and
     * clears it, and .Lscanline_done restores it. */
    cpse r18,r24
    rjmp .Lanalysis_ram_to_rom_p5
    nop
/* For RAM->RAM, Z is a scratch pointer. Build next X one pixel early. */
.Lanalysis_ram_to_ram_p5:
    out  PIXOUT,r16
    ld   r16,X+
    movw ZL,r4
    add  ZL,r12
    adc  ZH,r13
.Lanalysis_ram_to_ram_p6:
    out  PIXOUT,r16
    ld   r16,X+
    movw XL,ZL
    dec  r23
    nop
.Lanalysis_ram_to_ram_p7:
    out  PIXOUT,r16
    ld   r16,X+
    breq .Lanalysis_ram_to_ram_done
    rjmp .Lanalysis_ram_p0
.Lanalysis_ram_to_ram_done:
    nop
    rjmp .Lscanline_done

