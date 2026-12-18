/* Native NMI-side device adapter, full resident source RAM variant.
 * io_read/write: r23:r22=address, write r20=byte; return r24=read byte,
 * r25=status. Preserve r2-r17/Y/Z/r20/r22:r23, r1=0. Unsupported=2.
 * reset: no arguments, returns r24=status; normal source ABI preservation.
 *
 * REQUIRED spy_source_io_time: input r23:r22=address, r20=write byte,
 * r18=kind (0 read/1 write); output r21:r18=32-bit source bus timestamp,
 * r26=CPU open bus, r24=status; preserve r2-r17/Y/Z/r22:r23, r1=0.
 * Provider must account for source work, DMA stall and interrupt phase.
 * No AVR-wall-clock substitute or default fake provider is linked here.
 *
 * $2002 returns zero and resets the write latch: its value is discarded at
 * both original NMI sites. Do not use this as a general PPUSTATUS emulator.
 * OAM DMA supports page $02 only, as used by original $9303/$9305. It copies
 * live resident RAM, never a potentially stale external snapshot. Source
 * DMA time belongs to the clock provider, not a physical AVR busy wait.
 */
#include "source_abi.h"
#include "source_devices.h"
#include "resident_state.h"
#if SPY_BANKED_STATE
#error "NMI device adapter requires the full resident source RAM backend"
#endif
.macro CONTEXT
    ldi r24,lo8(SPY_DEVICE_CONTEXT+SPY_DEVICE_APU)
    ldi r25,hi8(SPY_DEVICE_CONTEXT+SPY_DEVICE_APU)
.endm
.section .text.spy_device_reset,"ax",@progbits
.global spy_device_reset
spy_device_reset:
    ldi r26,lo8(SPY_DEVICE_CONTEXT)
    ldi r27,hi8(SPY_DEVICE_CONTEXT)
    ldi r18,SPY_DEVICE_APU
.Ldevice_clear:
    st X+,r1
    dec r18
    brne .Ldevice_clear
    CONTEXT
    jmp spy_apu_bus_reset
.macro IO name,kind
.section .text.\name,"ax",@progbits
.global \name
\name:
    push r20
    push r22
    push r23
    push r30
    push r31
    SENTER
    mov r12,r20
    ldi r18,\kind
    mov r13,r18
    mov r16,r22
    mov r17,r23
    call .Ldevice_io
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
.endm
IO spy_action_io_read,0
IO spy_action_io_write,1
.section .text.spy_source_devices,"ax",@progbits
.Ldevice_io:
    /* Validate before requesting time or changing any device state. */
    cpi r17,0x20
    breq .Ldevice_check_ppu
    cpi r17,0x40
    SJNE .Ldevice_bad
    tst r13
    breq .Ldevice_check_apu_read
    cpi r16,0x14
    brlo .Ldevice_valid
    breq .Ldevice_check_dma
    cpi r16,0x17
    breq .Ldevice_valid
    cpi r16,0x15
    SJNE .Ldevice_bad
    sbrc r12,4
    rjmp .Ldevice_bad
    rjmp .Ldevice_valid
.Ldevice_check_apu_read:
    cpi r16,0x15
    SJNE .Ldevice_bad
    rjmp .Ldevice_valid
.Ldevice_check_dma:
    ldi r18,2
    cp r12,r18
    SJNE .Ldevice_bad
    rjmp .Ldevice_valid
.Ldevice_check_ppu:
    tst r13
    brne .Ldevice_ppu_write
    cpi r16,2
    SJNE .Ldevice_bad
    rjmp .Ldevice_valid
.Ldevice_ppu_write:
    cpi r16,0
    breq .Ldevice_valid
    cpi r16,1
    breq .Ldevice_valid
    cpi r16,3
    breq .Ldevice_valid
    cpi r16,5
    SJNE .Ldevice_bad
.Ldevice_valid:
    mov r18,r13
    call spy_source_io_time
    tst r24
    breq .Ldevice_have_time
    mov r25,r24
    clr r24
    ret
.Ldevice_have_time:
    tst r13
    brne .Ldevice_have_value
    mov r12,r26
.Ldevice_have_value:
    CONTEXT
    mov r22,r16
    mov r23,r17
    cpi r17,0x40
    brne .Ldevice_sync_ppu
    cpi r16,0x14
    breq .Ldevice_sync_ppu
    mov r26,r12
    tst r13
    brne .Ldevice_apu_write
    call spy_apu_bus_read
    mov r25,r24
    mov r24,r22
    ret
.Ldevice_apu_write:
    call spy_apu_bus_write
    rjmp .Ldevice_status
.Ldevice_sync_ppu:
    call spy_apu_bus_sync
    tst r24
    SJNE .Ldevice_status
    cpi r17,0x40
    breq .Ldevice_dma
    tst r13
    brne .Ldevice_write_ppu
    sts SPY_DEVICE_CONTEXT+SPY_DEVICE_LATCH,r1
    clr r24
    clr r25
    ret
.Ldevice_write_ppu:
    cpi r16,0
    breq .Ldevice_control
    cpi r16,1
    breq .Ldevice_mask
    cpi r16,3
    breq .Ldevice_oamaddr
    lds r18,SPY_DEVICE_CONTEXT+SPY_DEVICE_LATCH
    tst r18
    brne .Ldevice_scroll_y
    sts SPY_DEVICE_CONTEXT+SPY_DEVICE_SCROLL_X,r12
    ldi r18,1
    rjmp .Ldevice_scroll_latch
.Ldevice_scroll_y:
    sts SPY_DEVICE_CONTEXT+SPY_DEVICE_SCROLL_Y,r12
    clr r18
.Ldevice_scroll_latch:
    sts SPY_DEVICE_CONTEXT+SPY_DEVICE_LATCH,r18
    rjmp .Ldevice_ok
.Ldevice_control:
    sts SPY_DEVICE_CONTEXT+SPY_DEVICE_CONTROL,r12
    rjmp .Ldevice_ok
.Ldevice_oamaddr:
    sts SPY_DEVICE_CONTEXT+SPY_DEVICE_OAMADDR,r12
    rjmp .Ldevice_ok
.Ldevice_mask:
    mov r20,r12
    ldi r22,lo8(SPY_PPU_REGISTERS+PPU_EFFECTIVE_MASK)
    ldi r23,hi8(SPY_PPU_REGISTERS+PPU_EFFECTIVE_MASK)
    ldi r24,hh8(SPY_PPU_REGISTERS+PPU_EFFECTIVE_MASK)
    call SpiRamWriteU8
    rjmp .Ldevice_ok
.Ldevice_dma:
    lds r16,SPY_DEVICE_CONTEXT+SPY_DEVICE_OAMADDR
    ldi r22,lo8(SPY_DEVICE_OAM)
    ldi r23,hi8(SPY_DEVICE_OAM)
    add r22,r16
    adc r23,r1
    ldi r24,hh8(SPY_DEVICE_OAM)
    ldi r20,lo8(SPY_RESIDENT_STATE_BASE+0x200)
    ldi r21,hi8(SPY_RESIDENT_STATE_BASE+0x200)
    clr r18
    ldi r19,1
    sub r18,r16
    sbc r19,r1
    call SpiRamWriteFrom
    tst r16
    breq .Ldevice_ok
    ldi r22,lo8(SPY_DEVICE_OAM)
    ldi r23,hi8(SPY_DEVICE_OAM)
    ldi r24,hh8(SPY_DEVICE_OAM)
    ldi r20,lo8(SPY_RESIDENT_STATE_BASE+0x300)
    ldi r21,hi8(SPY_RESIDENT_STATE_BASE+0x300)
    sub r20,r16
    sbc r21,r1
    mov r18,r16
    clr r19
    call SpiRamWriteFrom
.Ldevice_ok:
    clr r24
.Ldevice_status:
    mov r25,r24
    clr r24
    ret
.Ldevice_bad:
    ldi r25,2
    clr r24
    ret
