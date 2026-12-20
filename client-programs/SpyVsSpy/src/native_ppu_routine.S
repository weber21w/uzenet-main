/* Original $9425..$9430 attribute-upload loop,17 source clocks per byte.
 * Copy at most8 records strictly inside the existing quiet interval. Admit
 * only original $23C0+X, increment1 and X<64. Other PPU domains, transitions
 * and partial instruction clocks retain their scalar handlers.
 */
#include "source_abi.h"
#include "timed_world.h"
#include "ppu_config.h"
.section .spy_m13_low,"ax",@progbits
.macro PPU_GUARD branch
    \branch .Lppu_guard\@
    rjmp .Lnone
.Lppu_guard\@:
.endm
.global spy_native_ppu_9425,spy_native_ppu_taken
spy_native_ppu_9425:
    cpi r16,17
    PPU_GUARD brsh
    tst r11
    PPU_GUARD breq
    mov r18,r3
    cpi r18,64
    PPU_GUARD brlo
    lds r18,SPY_DEVICE_CONTEXT+SPY_DEVICE_CONTROL
    sbrc r18,2
    rjmp .Lnone
    push r8
    push r9
    push r10
    push r12
    mov r10,r16
    clr r8
.Lcount:
    cpi r16,17
    brlo .Lcounted
    subi r16,17
    inc r8
    mov r18,r3
    add r18,r8
    cpi r18,64
    breq .Lcounted
    mov r18,r8
    cpi r18,8
    brlo .Lcount
.Lcounted:
    mov r9,r16
    mov r16,r10
    ldi r24,1
    ldi r22,lo8(SPY_PPU_REGISTERS+PPU_ADDRESS_LO)
    ldi r23,hi8(SPY_PPU_REGISTERS+PPU_ADDRESS_LO)
    call SpiRamReadU8
    mov r12,r24
    inc r22
    ldi r24,1
    call SpiRamReadU8
    cpi r24,0x23
    breq .Laddress_high_valid
    rjmp .Lrestore_none
.Laddress_high_valid:
    mov r18,r3
    subi r18,lo8(-0xc0)
    cp r18,r12
    breq .Laddress_low_valid
    rjmp .Lrestore_none
.Laddress_low_valid:
spy_native_ppu_taken:
    mov r22,r3
    subi r22,lo8(-0x20)
    ldi r23,1
    ldi r24,1
    ldi r20,lo8(spy_banked_dma_buffer)
    ldi r21,hi8(spy_banked_dma_buffer)
    mov r18,r8
    clr r19
    call SpiRamReadInto
    mov r22,r3
    subi r22,lo8(-(SPY_PPU_NAMETABLES+0x3c0))
    ldi r23,hi8(SPY_PPU_NAMETABLES+0x3c0)
    ldi r24,1
    ldi r20,lo8(spy_banked_dma_buffer+8)
    ldi r21,hi8(spy_banked_dma_buffer+8)
    mov r18,r8
    clr r19
    call SpiRamReadInto
    ldi r26,lo8(spy_banked_dma_buffer)
    ldi r27,hi8(spy_banked_dma_buffer)
    ldi r30,lo8(spy_banked_dma_buffer+8)
    ldi r31,hi8(spy_banked_dma_buffer+8)
    mov r18,r8
.Lcompare:
    ld r19,X+
    ld r20,Z+
    cp r19,r20
    brne .Lwrite
    dec r18
    brne .Lcompare
    rjmp .Lcopied
.Lwrite:
    ldi r20,lo8(spy_banked_dma_buffer)
    ldi r21,hi8(spy_banked_dma_buffer)
    mov r18,r8
    clr r19
    ldi r24,1
    call SpiRamWriteFrom
.Lcopied:
#ifdef SPY_BULK_TRACE
    call spy_native_ppu_trace
#endif
    /* Match the final PPUDATA bus cycle. INX/JMP leave five pending clocks. */
    mov r18,r10
    sub r18,r9
    mov r10,r18
    mov r22,r18
    subi r22,5
    clr r23
    call spy_source_clock_advance
    tst r24
    breq .Lclock_ok
    jmp spy_m13_source_abort
.Lclock_ok:
    lds r18,SPY_SOURCE_CLOCK_CONTEXT
    lds r19,SPY_SOURCE_CLOCK_CONTEXT+1
    lds r20,SPY_SOURCE_CLOCK_CONTEXT+2
    lds r21,SPY_SOURCE_CLOCK_CONTEXT+3
    ldi r24,lo8(SPY_DEVICE_CONTEXT+SPY_DEVICE_APU)
    ldi r25,hi8(SPY_DEVICE_CONTEXT+SPY_DEVICE_APU)
    call spy_apu_bus_sync
    tst r24
    breq .Lapu_ok
    jmp spy_m13_source_abort
.Lapu_ok:
    mov r20,r12
    add r20,r8
    ldi r24,1
    ldi r22,lo8(SPY_PPU_REGISTERS+PPU_ADDRESS_LO)
    ldi r23,hi8(SPY_PPU_REGISTERS+PPU_ADDRESS_LO)
    call SpiRamWriteU8
    /* The last record advances $23FF to $2400, retaining the raw address. */
    tst r20
    brne .Laddress_done
    inc r22
    ldi r20,0x24
    call SpiRamWriteU8
.Laddress_done:
    ldi r26,lo8(spy_banked_dma_buffer-1)
    ldi r27,hi8(spy_banked_dma_buffer-1)
    add r26,r8
    adc r27,r1
    ld r2,X
    add r3,r8
    mov r6,r3
    clr r5
    ldi r18,5
    mov r13,r18
    mov r16,r9
    pop r12
    pop r10
    pop r9
    pop r8
    ldi r24,1
    ret
.Lrestore_none:
    pop r12
    pop r10
    pop r9
    pop r8
.Lnone:
    clr r24
    ret
