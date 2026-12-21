#include <avr/io.h>
#include "asset-catalog.h"
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
#define input (s240_workspace+41)
.section .text.RouteLoad,"ax",@progbits
.global RouteLoad
.type RouteLoad,@function
/* Same route-history/variant rules as routes.inc; default compressed assets.
 * r6/r7 scratch/index, r8:r9 cell, r10 choice/edge, r11 n/group,
 * r12:r13 count, r14:r15 cursor, r16:r17 size, Y sector buffer. */
RouteLoad:
    ldi r26,0
    ldi r27,0
    ldi r30,lo8(pm(.Lroute_start))
    ldi r31,hi8(pm(.Lroute_start))
#if GAUNTLET_TAS_COMPAT
    jmp __prologue_saves__+8
#else
    jmp __prologue_saves__+8
#endif
.Lroute_start:
    mov r14,r24
    ldi r24,lo8(s240_workspace)
    ldi r25,hi8(s240_workspace)
    call pf_mount
    tst r24
    breq 1f
    ldi r24,1
    rjmp .Lroute_return
1:  ldi r28,lo8(input)
    ldi r29,hi8(input)
    ldi r24,ASSET_ROUTES
    call BootFsOpen
    tst r24
    breq 1f
    ldi r24,18
    rjmp .Lroute_return
1:  ldi r22,16
    rcall .Lroute_exact
    tst r24
    brne 1f
    rjmp .Lroute_read_error
1:  movw r24,r28
    ldi r22,lo8(.Lroute_magic)
    ldi r23,hi8(.Lroute_magic)
    ldi r20,4
    clr r21
#if GAUNTLET_TAS_COMPAT
    call memcmp_P
#else
    call memcmp_P
#endif
    or r24,r25
    breq 1f
    rjmp .Lroute_format_error
1:  ldi r30,lo8(s240_workspace+23)
    ldi r31,hi8(s240_workspace+23)
    ldi r26,lo8(input+4)
    ldi r27,hi8(input+4)
    ldi r18,4
.Lroute_filesize:
    ld r24,X+
    ld r25,Z+
    cp r24,r25
    breq 1f
    rjmp .Lroute_format_error
1:  dec r18
    brne .Lroute_filesize
    ldd r12,Y+8
    ldd r13,Y+9
    ldi r22,46
    clr r23
    rcall .Lroute_seek16
.Lroute_entry:
    mov r24,r12
    or r24,r13
    brne 1f
    rjmp .Lroute_format_error
1:  ldi r24,1
    sub r12,r24
    sbc r13,r1
    ldi r22,4
    rcall .Lroute_exact
    tst r24
    brne 1f
    rjmp .Lroute_read_error
1:  ld r24,Y
    lds r25,gauntlet_level
    cp r24,r25
    brne .Lroute_entry
    ldd r24,Y+1
    cp r24,r14
    brne .Lroute_entry
    ldd r10,Y+2
    ldd r11,Y+3
    ldi r24,5
    cp r11,r24
    brlo 1f
    rjmp .Lroute_format_error
1:  ldi r24,6
    mul r11,r24
    movw r22,r0
    clr r1
    subi r22,-16
    sbci r23,-1
    rcall .Lroute_seek16
    ldi r22,6
    rcall .Lroute_exact
    tst r24
    brne 1f
    rjmp .Lroute_read_error
1:  ldd r16,Y+4
    ldd r17,Y+5
    cpi r16,lo8(17079)
    ldi r24,hi8(17079)
    cpc r17,r24
    brsh 1f
    rjmp .Lroute_format_error
1:  sbrc r17,7
    rjmp .Lroute_format_error
    ld r22,Y
    ldd r23,Y+1
    ldd r24,Y+2
    ldd r25,Y+3
    call pf_lseek
    tst r24
    breq 1f
    rjmp .Lroute_read_error
1:  ldi r24,16
    clr r25
    movw r22,r16
    subi r22,16
    sbci r23,0
    clr r20
    call CompressedAsset
    tst r24
    breq 1f
    rjmp .Lroute_read_error
1:  ldi r24,128
    cp r10,r24
    brsh .Lroute_variants
    mov r24,r10
    andi r24,7
    call GameBit
    mov r6,r24
    mov r22,r10
    lsr r22
    lsr r22
    lsr r22
    clr r23
    subi r22,lo8(-120240)
    sbci r23,hi8(-120240)
    ldi r24,1
    call SpiRamReadU8
    or r24,r6
    mov r20,r24
    ldi r24,1
    call SpiRamWriteU8
.Lroute_variants:
    ldi r22,lo8(17077)
    ldi r23,hi8(17077)
    ldi r18,2
    rcall .Lroute_read
    ld r12,Y
    ldd r13,Y+1
    ldi r24,lo8(17079)
    mov r14,r24
    ldi r24,hi8(17079)
    mov r15,r24
.Lroute_variant:
    mov r24,r12
    or r24,r13
    brne 1f
    rjmp .Lroute_video
1:  ldi r24,1
    sub r12,r24
    sbc r13,r1
    movw r24,r14
    adiw r24,3
    cp r16,r24
    cpc r17,r25
    brsh 1f
    rjmp .Lroute_format_error
1:  movw r22,r14
    ldi r18,3
    rcall .Lroute_read
    ld r8,Y
    ldd r9,Y+1
    ldd r11,Y+2
    ldi r24,5
    cp r11,r24
    brlo 1f
    rjmp .Lroute_format_error
1:  ldi r24,lo8(840)
    ldi r25,hi8(840)
    cp r8,r24
    cpc r9,r25
    brlo 1f
    rjmp .Lroute_format_error
1:  ldi r24,3
    add r14,r24
    adc r15,r1
    clr r10
    clr r7
.Lroute_path:
    cp r7,r11
    brsh .Lroute_path_done
    movw r22,r14
    clr r24
    call SpiRamReadU8
    ldi r18,1
    add r14,r18
    adc r15,r1
    cpi r24,128
    brlo 1f
    rjmp .Lroute_format_error
1:  mov r22,r24
    lsr r22
    lsr r22
    lsr r22
    clr r23
    subi r22,lo8(-120240)
    sbci r23,hi8(-120240)
    /* GameBit preserves the prepared raw SPI address. */
    andi r24,7
    call GameBit
    mov r6,r24
    ldi r24,1
    call SpiRamReadU8
    and r24,r6
    breq .Lroute_path_next
    mov r24,r7
    call GameBit
    or r10,r24
.Lroute_path_next:
    inc r7
    rjmp .Lroute_path
.Lroute_path_done:
    ldi r24,17
    clr r25
    mov r18,r11
    tst r18
    breq .Lroute_span
.Lroute_span_shift:
    lsl r24
    rol r25
    dec r18
    brne .Lroute_span_shift
.Lroute_span:
    movw r6,r24
    add r24,r14
    adc r25,r15
    cp r16,r24
    cpc r17,r25
    brsh 1f
    rjmp .Lroute_format_error
1:  ldi r24,17
    mul r10,r24
    movw r22,r0
    clr r1
    add r22,r14
    adc r23,r15
    ldi r18,17
    rcall .Lroute_read
    add r14,r6
    adc r15,r7
    movw r24,r8
    ldi r22,30
    clr r23
#if GAUNTLET_TAS_COMPAT
    call __udivmodhi4
#else
    call __udivmodhi4
#endif
    mov r6,r24
    mov r7,r22
    ldi r18,31
    mul r22,r18
    movw r22,r0
    clr r1
    add r22,r6
    adc r23,r1
    subi r22,lo8(-1297)
    sbci r23,hi8(-1297)
    ld r20,Y
    clr r24
    call SpiRamWriteU8
    ldi r18,lo8(496)
    mul r7,r18
    movw r24,r0
    ldi r18,hi8(496)
    mul r7,r18
    add r25,r0
    clr r1
    mov r18,r6
    lsl r18
    add r24,r18
    adc r25,r1
    subi r24,lo8(-3189)
    sbci r25,hi8(-3189)
    movw r22,r28
    subi r22,-1
    sbci r23,-1
#if GAUNTLET_TAS_COMPAT
    call GuiWriteTile
#else
    call GuiWriteTile
#endif
    rjmp .Lroute_variant
.Lroute_video:
    call GuiScene
    rjmp .Lroute_return
.Lroute_format_error:
    ldi r24,20
    rjmp .Lroute_return
.Lroute_read_error:
    ldi r24,19
.Lroute_return:
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r30,14
#if GAUNTLET_TAS_COMPAT
    jmp __epilogue_restores__+8
#else
    jmp __epilogue_restores__+8
#endif
.Lroute_read:
    clr r19
    movw r20,r28
    clr r24
    jmp SpiRamReadInto
.Lroute_exact:
    clr r23
    movw r24,r28
    jmp ReadExact
.Lroute_seek16:
    clr r24
    clr r25
    call pf_lseek
    tst r24
    breq 1f
    /* Drop this helper's return address on failure. */
    pop r18
    pop r18
    rjmp .Lroute_read_error
1:  ret
.size RouteLoad,.-RouteLoad
.section .progmem.data.route_loader,"a",@progbits
.Lroute_magic: .ascii "GRA2"
.section .text.GuiScene,"ax",@progbits
.global GuiScene
.type GuiScene,@function
GuiScene:
    ldi r22,16
    clr r23
    ldi r20,lo8(s240_lut)
    ldi r21,hi8(s240_lut)
    ldi r18,0
    ldi r19,4
    clr r24
    call SpiRamReadInto
    ldi r22,lo8(1040)
    ldi r23,hi8(1040)
    ldi r20,lo8(s240_pair_lut)
    ldi r21,hi8(s240_pair_lut)
    ldi r18,1
    ldi r19,1
    clr r24
    call SpiRamReadInto
    ldi r22,lo8(2165)
    ldi r23,hi8(2165)
    clr r24
    clr r25
#if GAUNTLET_TAS_COMPAT
    call GuiReadTiles
#else
    call GuiReadTiles
#endif
    ldi r24,lo8(1297)
    ldi r25,hi8(1297)
#if GAUNTLET_TAS_COMPAT
    call GuiReadMap
#else
    call GuiReadMap
#endif
    sts s240_address,r1
    ldi r24,hi8(3189)
    sts s240_address+1,r24
    ldi r24,lo8(3189)
    sts s240_address+2,r24
#if GAUNTLET_WRAP_RENDERER
    sts w_delta,r1
#endif
    ldi r24,62
    sts s240_stride_lo,r24
    sts s240_stride_hi,r1
    sts s240_fine,r1
    sts s240_yfine,r1
    clr r24
    ret
.size GuiScene,.-GuiScene
#endif
