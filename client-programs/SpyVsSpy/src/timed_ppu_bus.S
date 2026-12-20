/* Extend the native NMI device adapter with $2006/$2007 cache writes.
 * Same write ABI as spy_action_io_write: addressr23:r22, valuer20;
 * statusr25; retainr20/r22:r23/Z and saved ABI. No timing feed or flash writes.
 * PPUSTATUS/NMI-line semantics remain those of the explicitly limited adapter.
 */
#include "source_abi.h"
#include "timed_nmi.h"
.section .text.spy_timed_ppu_write,"ax",@progbits
.global spy_timed_ppu_write
spy_timed_ppu_write:
    cpi r23,0x20
    brne .Ltp_other
    cpi r22,6
    breq .Ltp_enter
    cpi r22,7
    breq .Ltp_enter
.Ltp_other:
    jmp spy_action_io_write
.Ltp_enter:
    push r20
    push r22
    push r23
    push r30
    push r31
    SENTER
    mov r12,r20
    mov r16,r22
    ldi r18,1
    call spy_source_io_time
    tst r24
    brne .Ltp_return
    ldi r24,lo8(SPY_DEVICE_CONTEXT+SPY_DEVICE_APU)
    ldi r25,hi8(SPY_DEVICE_CONTEXT+SPY_DEVICE_APU)
    call spy_apu_bus_sync
    tst r24
    brne .Ltp_return
    cpi r16,7
    breq .Ltp_data
    lds r18,SPY_DEVICE_CONTEXT+SPY_DEVICE_LATCH
    tst r18
    brne .Ltp_address_low
    mov r18,r12
    andi r18,63
    sts SPY_TIMED_PPU_HIGH,r18
    ldi r18,1
    sts SPY_DEVICE_CONTEXT+SPY_DEVICE_LATCH,r18
    rjmp .Ltp_ok
.Ltp_address_low:
    ldi r22,lo8(SPY_PPU_REGISTERS+PPU_ADDRESS_LO)
    ldi r23,hi8(SPY_PPU_REGISTERS+PPU_ADDRESS_LO)
    ldi r24,hh8(SPY_PPU_REGISTERS+PPU_ADDRESS_LO)
    mov r20,r12
    call SpiRamWriteU8
    inc r22
    lds r20,SPY_TIMED_PPU_HIGH
    call SpiRamWriteU8
    sts SPY_DEVICE_CONTEXT+SPY_DEVICE_LATCH,r1
    rjmp .Ltp_ok
.Ltp_data:
    ldi r22,lo8(SPY_PPU_REGISTERS+PPU_ADDRESS_LO)
    ldi r23,hi8(SPY_PPU_REGISTERS+PPU_ADDRESS_LO)
    ldi r24,hh8(SPY_PPU_REGISTERS+PPU_ADDRESS_LO)
    call SpiRamReadU8
    mov r16,r24
    inc r22
    ldi r24,hh8(SPY_PPU_REGISTERS+PPU_ADDRESS_HI)
    call SpiRamReadU8
    mov r25,r24
    mov r24,r16
    ldi r22,1
    clr r23
    mov r20,r12
    lds r18,SPY_DEVICE_CONTEXT+SPY_DEVICE_CONTROL
    sbrc r18,2
    rjmp .Ltp_increment32
    ldi r18,1
    rjmp .Ltp_fill
.Ltp_increment32:
    ldi r18,32
.Ltp_fill:
    call spy_ppu_fill_2007
.Ltp_ok:
    clr r24
.Ltp_return:
    mov r25,r24
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r31
    pop r30
    pop r23
    pop r22
    pop r20
    ret
