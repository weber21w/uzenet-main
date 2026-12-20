/* Production bus/clock bridge for direct native NMI blocks. No timestamp feed.
 * CPU read/write: r23:r22=source address, r17:r16=literal source instruction PC;
 * write r20=value. Read returnsr24=value. Errors unwind the timed NMI entry.
 * All source CPU registers and pending clocks live in saved AVR low registers.
 */
#include "source_abi.h"
#include "timed_nmi.h"
.section .text.spy_timed_nmi_cpu_read,"ax",@progbits
.global spy_timed_nmi_cpu_read
spy_timed_nmi_cpu_read:
    cpi r23,0x20
    brlo .Lsn_read_data
    cpi r23,0x80
    brsh .Lsn_read_data
    sts SPY_TIMED_NMI_CONTEXT+3,r16
    sts SPY_TIMED_NMI_CONTEXT+4,r17
    push r22
    push r23
    call spy_timed_nmi_flush
    pop r23
    pop r22
    call spy_action_io_read
    rjmp .Lsn_read_status
.Lsn_read_data:
    call spy_data_read
.Lsn_read_status:
    tst r25
    breq .Lsn_read_ok
    mov r24,r25
    jmp spy_timed_nmi_abort
.Lsn_read_ok:
    ret
.section .text.spy_timed_nmi_cpu_write,"ax",@progbits
.global spy_timed_nmi_cpu_write
spy_timed_nmi_cpu_write:
    cpi r23,0x20
    brlo .Lsn_write_data
    cpi r23,0x80
    brsh .Lsn_write_data
    sts SPY_TIMED_NMI_CONTEXT+3,r16
    sts SPY_TIMED_NMI_CONTEXT+4,r17
    push r20
    push r22
    push r23
    call spy_timed_nmi_flush
    pop r23
    pop r22
    pop r20
    call spy_timed_ppu_write
    tst r25
    brne .Lsn_write_bad
    cpi r23,0x40
    brne .Lsn_write_ok
    cpi r22,0x14
    brne .Lsn_write_ok
    /* Original no-DMC OAM DMA: halt/alignment plus512 transfer clocks.
     * Same StartCpuCycle timestamp convention as the pinned Mesen oracle. */
    lds r18,SPY_SOURCE_CLOCK_CONTEXT
    ldi r22,1
    ldi r23,2
    sbrs r18,0
    inc r22
    call spy_source_clock_advance
    ret
.Lsn_write_data:
    call spy_data_write
    tst r25
    breq .Lsn_write_ok
.Lsn_write_bad:
    mov r24,r25
    jmp spy_timed_nmi_abort
.Lsn_write_ok:
    ret
.section .text.spy_source_io_time,"ax",@progbits
.global spy_source_io_time
spy_source_io_time:
    lds r18,SPY_SOURCE_CLOCK_CONTEXT+0
    lds r19,SPY_SOURCE_CLOCK_CONTEXT+1
    lds r20,SPY_SOURCE_CLOCK_CONTEXT+2
    lds r21,SPY_SOURCE_CLOCK_CONTEXT+3
    /* All source APU status reads use AD $4015: prior operand bus is $40,
     * so the only modeled open-bus bit (bit5) is clear. PPU reads discard A. */
    clr r26
    clr r24
    ret
.section .text.spy_timed_nmi_begin,"ax",@progbits
.global spy_timed_nmi_begin
spy_timed_nmi_begin:
    ZGET r19,7
    ldi r20,0x40
    sbrc r19,6
    rjmp .Lsn_begin_selected
    ldi r20,0x80
    sbrc r19,7
    rjmp .Lsn_begin_selected
    ldi r20,2
    sbrc r19,1
    rjmp .Lsn_begin_selected
    ldi r20,4
    sbrc r19,2
    rjmp .Lsn_begin_selected
    ldi r20,8
    sbrc r19,3
    rjmp .Lsn_begin_selected
    ldi r20,16
    sbrc r19,4
    rjmp .Lsn_begin_selected
    ldi r20,32
    sbrc r19,5
    rjmp .Lsn_begin_selected
    mov r20,r19
    andi r20,1
.Lsn_begin_selected:
    ldi r22,lo8(SPY_PPU_REGISTERS+PPU_LAST_REQUEST)
    ldi r23,hi8(SPY_PPU_REGISTERS+PPU_LAST_REQUEST)
    ldi r24,hh8(SPY_PPU_REGISTERS+PPU_LAST_REQUEST)
    call SpiRamWriteU8
    clr r24
    ret
.section .text.spy_timed_nmi_finish,"ax",@progbits
.global spy_timed_nmi_finish
spy_timed_nmi_finish:
    lds r18,SPY_SOURCE_CLOCK_CONTEXT+0
    lds r19,SPY_SOURCE_CLOCK_CONTEXT+1
    lds r20,SPY_SOURCE_CLOCK_CONTEXT+2
    lds r21,SPY_SOURCE_CLOCK_CONTEXT+3
    ldi r24,lo8(SPY_DEVICE_CONTEXT+SPY_DEVICE_APU)
    ldi r25,hi8(SPY_DEVICE_CONTEXT+SPY_DEVICE_APU)
    jmp spy_apu_bus_sync
