#include <avr/io.h>
#include "../src/mode13_config.h"
.section .bss
.global m13_test_control,m13_test_mask,m13_test_status,m13_test_show
m13_test_show: .skip 1
m13_test_control: .skip 1
m13_test_mask: .skip 1
m13_test_status: .skip 1
#ifdef SPY_RAM13
.global m13_test_operation
m13_test_operation: .skip 1
#ifdef SPY_R13_JOBS
.global spy_oam_front_extent
/* Arbitrary host OAM has no proven prefix. Zero selects conservative64. */
spy_oam_front_extent: .skip 1
#endif
#endif
.section .text.main,"ax",@progbits
.global main,m13_test_ready,m13_test_built
main:
    cli
    sts render_lines_count,r1
    sbi _SFR_IO_ADDR(PORTD),PD6
    sbi _SFR_IO_ADDR(PORTA),PA4
    sbi _SFR_IO_ADDR(DDRA),PA4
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
m13_test_ready:
    lds r24,m13_test_control
    lds r22,m13_test_mask
#ifdef SPY_RAM13
    lds r18,m13_test_operation
    tst r18
    breq .Lrender
    cpi r18,2
    breq .Lprepared
#ifdef SPY_R13_JOBS
    cpi r18,3
    breq .Lhud_geometry
    cpi r18,4
    breq .Lchr_dictionary
#endif
    call spy_r13_retain
    rjmp .Lstatus
.Lprepared:
    call spy_r13_render_preflight
    rjmp .Lstatus
#ifdef SPY_R13_JOBS
.Lhud_geometry:
    call spy_r13_hud_prepare
    clr r24
    rjmp .Lstatus
.Lchr_dictionary:
    /* Exhaustive decoder proof, outside game/job storage before scanout. */
    ldi r24,lo8(spy_r13_chr_bank0+4096)
    ldi r25,hi8(spy_r13_chr_bank0+4096)
    movw r4,r24
    ldi r24,0
    ldi r25,0xa0
    movw r2,r24
.Lchr_dictionary_row:
    movw r30,r4
    call spy_r13_bank1_row
    ldi r24,1
    movw r22,r2
    mov r20,r12
    call SpiRamWriteU8
    inc r22
    mov r20,r13
    call SpiRamWriteU8
    ldi r18,2
    add r2,r18
    adc r3,r1
    add r4,r18
    adc r5,r1
    mov r18,r3
    cpi r18,0xb0
    brne .Lchr_dictionary_row
    clr r24
    rjmp .Lstatus
#endif
.Lrender:
#endif
    call spy_m13_render
#ifdef SPY_RAM13
.Lstatus:
#endif
    sts m13_test_status,r24
m13_test_built:
    lds r18,m13_test_show
    tst r18
    brne .Lshow
    rjmp m13_test_ready
.Lshow:
    sei
    ldi r24,1
    clr r25
    call WaitVsync
    ldi r18,SPY_ACTIVE_LINES
    sts render_lines_count,r18
.global m13_test_visible
m13_test_visible:
    rjmp m13_test_visible
