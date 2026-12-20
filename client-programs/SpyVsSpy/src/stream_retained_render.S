/* Exact retained streamed pixels. Cold path handles any BG/control/palette
 * change. OAM changes invalidate source tile rows, including first-eight
 * admission changes elsewhere on an affected scanline. No art substitution.
 * Internal source aliases are backed/restored separately by the presenter.
 */
#include "source_abi.h"
#include "ppu_config.h"
#define H_HEADER 0x1b000
#define H_NT 0x1b040
#define H_OAM 0x1b440
#define H_ALIAS 0x1b550
#define SCRATCH (ram_tiles+1760)
.macro R_NE target
    breq .R_ne_skip\@
    jmp \target
.R_ne_skip\@:
.endm
.macro R_EQ target
    brne .R_eq_skip\@
    jmp \target
.R_eq_skip\@:
.endm
.section .bss
.global spy_stream_retained_valid
spy_stream_retained_valid: .skip 1
.macro R_TRANSFER function,address,buffer,length
    ldi r24,hh8(\address)
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    ldi r20,lo8(\buffer)
    ldi r21,hi8(\buffer)
    ldi r18,lo8(\length)
    ldi r19,hi8(\length)
    call \function
.endm
.section .text.spy_stream_front_restore,"ax",@progbits
.global spy_stream_front_restore
spy_stream_front_restore:
    lds r18,spy_stream_retained_valid
    tst r18
    breq .R_restore_done
    R_TRANSFER SpiRamReadInto,H_ALIAS,0x100,144
    R_TRANSFER SpiRamReadInto,H_ALIAS+144,0xd1c,256
    R_TRANSFER SpiRamReadInto,H_ALIAS+400,0xe34,160
.R_restore_done:
    ret
.section .text.spy_runtime_render,"ax",@progbits
.global spy_runtime_render,spy_stream_retained_cold,spy_stream_retained_update
spy_runtime_render:
    SENTER
    ldi r24,hh8(SPY_SPI_STATE)
    ldi r22,lo8(SPY_SPI_STATE)
    ldi r23,hi8(SPY_SPI_STATE)
    call SpiRamReadU8
    mov r16,r24
    ldi r24,hh8(SPY_PPU_REGISTERS)
    ldi r22,lo8(SPY_PPU_REGISTERS)
    ldi r23,hi8(SPY_PPU_REGISTERS)
    call SpiRamReadU8
    mov r17,r24
    lds r18,spy_stream_retained_valid
    tst r18
    R_EQ spy_stream_retained_cold
    R_TRANSFER SpiRamReadInto,H_HEADER,SCRATCH,2
    lds r18,SCRATCH
    cp r18,r16
    R_NE spy_stream_retained_cold
    lds r18,SCRATCH+1
    cp r18,r17
    R_NE spy_stream_retained_cold
    /* Compare source palette. A changed color permits a fresh compact pool. */
    ldi r18,2
    mov r12,r18
    clr r13
.R_palette_compare:
    mov r18,r13
    ldi r18,lo8(SPY_PPU_PALETTE)
    mov r14,r18
    ldi r18,hi8(SPY_PPU_PALETTE)
    mov r15,r18
    add r14,r13
    adc r15,r1
    ldi r28,lo8(H_HEADER+2)
    ldi r29,hi8(H_HEADER+2)
    add r28,r13
    adc r29,r1
    rcall .R_compare16
    tst r24
    R_NE spy_stream_retained_cold
    ldi r18,16
    add r13,r18
    dec r12
    brne .R_palette_compare
    ldi r18,lo8(SPY_PPU_NAMETABLES)
    mov r14,r18
    ldi r18,hi8(SPY_PPU_NAMETABLES)
    mov r15,r18
    ldi r18,4
    sbrc r16,0
    add r15,r18
    ldi r28,lo8(H_NT)
    ldi r29,hi8(H_NT)
    ldi r18,64
    mov r12,r18
.R_nt_compare:
    rcall .R_compare16
    tst r24
    R_NE spy_stream_retained_cold
    ldi r18,16
    add r14,r18
    adc r15,r1
    adiw r28,16
    dec r12
    brne .R_nt_compare
    /* An unchanged source picture needs no sprite/workspace rebuild or
     * history writes. Compare OAM before touching the live palette pages. */
    ldi r18,lo8(SPY_SPI_STATE+0x200)
    mov r14,r18
    ldi r18,hi8(SPY_SPI_STATE+0x200)
    mov r15,r18
    ldi r28,lo8(H_OAM)
    ldi r29,hi8(H_OAM)
    ldi r18,16
    mov r12,r18
.R_oam_compare:
    rcall .R_compare16
    tst r24
    brne spy_stream_retained_update
    ldi r18,16
    add r14,r18
    adc r15,r1
    adiw r28,16
    dec r12
    brne .R_oam_compare
    rjmp .R_guard_only
spy_stream_retained_update:
    mov r24,r16
    call spy_stream_reuse_stage
    tst r22
    breq .R_idle
    mov r24,r16
    mov r22,r17
    call spy_stream_incremental
    rjmp .R_composed
.R_idle:
    mov r24,r16
    mov r22,r17
    call spy_stream_incremental_idle
    rjmp .R_composed
spy_stream_retained_cold:
    mov r24,r16
    mov r22,r17
    call spy_stream_background
    tst r24
    R_NE .R_return
    mov r24,r16
    mov r22,r17
    call spy_stream_sprites
    tst r24
    R_NE .R_return
    /* Commit complete NT/palette history only when its cold path changed. */
    ldi r18,lo8(SPY_PPU_NAMETABLES)
    mov r14,r18
    ldi r18,hi8(SPY_PPU_NAMETABLES)
    mov r15,r18
    ldi r18,4
    sbrc r16,0
    add r15,r18
    ldi r28,lo8(H_NT)
    ldi r29,hi8(H_NT)
    ldi r18,64
    mov r12,r18
.R_save_nt:
    rcall .R_copy16
    ldi r18,16
    add r14,r18
    adc r15,r1
    adiw r28,16
    dec r12
    brne .R_save_nt
    ldi r18,lo8(SPY_PPU_PALETTE)
    mov r14,r18
    ldi r18,hi8(SPY_PPU_PALETTE)
    mov r15,r18
    ldi r28,lo8(H_HEADER+2)
    ldi r29,hi8(H_HEADER+2)
    rcall .R_copy16
    ldi r18,16
    add r14,r18
    adc r15,r1
    adiw r28,16
    rcall .R_copy16
    mov r20,r16
    ldi r24,hh8(H_HEADER)
    ldi r22,lo8(H_HEADER)
    ldi r23,hi8(H_HEADER)
    call SpiRamWriteU8
    mov r20,r17
    inc r22
    call SpiRamWriteU8
    clr r24
.R_composed:
    tst r24
    R_NE spy_stream_retained_cold
    ldi r18,lo8(SPY_SPI_STATE+0x200)
    mov r14,r18
    ldi r18,hi8(SPY_SPI_STATE+0x200)
    mov r15,r18
    ldi r28,lo8(H_OAM)
    ldi r29,hi8(H_OAM)
    ldi r18,16
    mov r12,r18
.R_save_oam:
    rcall .R_copy16
    ldi r18,16
    add r14,r18
    adc r15,r1
    adiw r28,16
    dec r12
    brne .R_save_oam
    R_TRANSFER SpiRamWriteFrom,H_ALIAS,0x100,144
    R_TRANSFER SpiRamWriteFrom,H_ALIAS+144,0xd1c,256
    R_TRANSFER SpiRamWriteFrom,H_ALIAS+400,0xe34,160
.R_guard_only:
    /* The shared compare/copy buffer is also the black raster guard tile. */
    ldi r26,lo8(SCRATCH)
    ldi r27,hi8(SCRATCH)
    ldi r18,32
    lds r19,spy_stream_guard_code
.R_guard:
    st X+,r19
    dec r18
    brne .R_guard
    call spy_stream_prime
    ldi r18,1
    sts spy_stream_retained_valid,r18
    clr r24
.R_return:
    SLEAVE
/* r15:r14=canonical SPI address, Y=history address; compare returnsr24=0/1.
 * Both addresses are bank1. Guard scratch only; live palettes stay unmodified.
 */
.R_compare16:
    ldi r24,1
    movw r22,r14
    ldi r20,lo8(SCRATCH)
    ldi r21,hi8(SCRATCH)
    ldi r18,16
    clr r19
    call SpiRamReadInto
    ldi r24,1
    movw r22,r28
    ldi r20,lo8(SCRATCH+16)
    ldi r21,hi8(SCRATCH+16)
    ldi r18,16
    clr r19
    call SpiRamReadInto
    ldi r26,lo8(SCRATCH)
    ldi r27,hi8(SCRATCH)
    ldi r30,lo8(SCRATCH+16)
    ldi r31,hi8(SCRATCH+16)
    ldi r18,16
.R_compare_byte:
    ld r19,X+
    ld r20,Z+
    cp r19,r20
    brne .R_different
    dec r18
    brne .R_compare_byte
    clr r24
    ret
.R_different:
    ldi r24,1
    ret
.R_copy16:
    ldi r24,1
    movw r22,r14
    ldi r20,lo8(SCRATCH)
    ldi r21,hi8(SCRATCH)
    ldi r18,16
    clr r19
    call SpiRamReadInto
    ldi r24,1
    movw r22,r28
    ldi r20,lo8(SCRATCH)
    ldi r21,hi8(SCRATCH)
    ldi r18,16
    clr r19
    jmp SpiRamWriteFrom
