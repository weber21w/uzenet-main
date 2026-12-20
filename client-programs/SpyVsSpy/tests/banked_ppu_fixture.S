/* Probe every physical byte in both SPI banks against the existing, independently
 * qualified source-data backend (canonical RAM) or unwrapped SPI (other data).
 */
#include <avr/io.h>
#include "../src/source_abi.h"
.section .bss
.global spy_oam,spy_line_admission,banked_probe_status
spy_oam: .skip 256
spy_line_admission: .skip 160
banked_probe_status: .skip 1
.section .text.main,"ax",@progbits
.global main,banked_probe_ready,banked_probe_loaded,banked_probe_done
main:
    cli
    sbi _SFR_IO_ADDR(PORTD),PD6
    sbi _SFR_IO_ADDR(PORTA),PA4
    sbi _SFR_IO_ADDR(DDRA),PA4
    sbi _SFR_IO_ADDR(DDRB),PB5
    sbi _SFR_IO_ADDR(DDRB),PB7
    ldi r24,(1<<SPE)|(1<<MSTR)
    out _SFR_IO_ADDR(SPCR),r24
    ldi r24,(1<<SPI2X)
    out _SFR_IO_ADDR(SPSR),r24
    cbi _SFR_IO_ADDR(PORTA),PA4
    ldi r24,1
    out _SFR_IO_ADDR(SPDR),r24
    .rept 16
    nop
    .endr
    ldi r24,0x40
    out _SFR_IO_ADDR(SPDR),r24
    .rept 16
    nop
    .endr
    sbi _SFR_IO_ADDR(PORTA),PA4
banked_probe_ready:
    nop
    call spy_state_load
banked_probe_loaded:
    nop
    ldi r24,lo8(spy_oam)
    ldi r25,hi8(spy_oam)
    call test_banked_source_span
    sts banked_probe_status,r24
banked_probe_done:
    rjmp banked_probe_done
.section .text.test_banked_source_span,"ax",@progbits
.global test_banked_source_span
test_banked_source_span:
    SENTER
    clr r12
    clr r16
    clr r17
.Lprobe_byte:
    movw r22,r16
    mov r24,r12
    ldi r20,0xa7
    ldi r21,0x5d
    call SpiRamReadU8
    tst r25
    brne .Lprobe_bad_abi
    cp r22,r16
    cpc r23,r17
    brne .Lprobe_bad_abi
    cpi r20,0xa7
    brne .Lprobe_bad_abi
    cpi r21,0x5d
    brne .Lprobe_bad_abi
    mov r13,r24
    movw r22,r16
    tst r12
    breq .Lprobe_raw
    cpi r17,8
    brsh .Lprobe_raw
    call test_unwrapped_data_read
    rjmp .Lprobe_compare
.Lprobe_raw:
    mov r24,r12
    call __real_SpiRamReadU8
.Lprobe_compare:
    cp r13,r24
    brne .Lprobe_bad_value
    subi r16,255
    sbci r17,255
    brne .Lprobe_byte
    inc r12
    ldi r18,2
    cp r12,r18
    brne .Lprobe_byte
    clr r24
    SLEAVE
.Lprobe_bad_abi:
    ldi r24,1
    SLEAVE
.Lprobe_bad_value:
    ldi r24,2
    SLEAVE
