/* Phase allocation: hot state/OAM/audio below $0400, line scratch aliases
 * the blanked FG cache. LUT and unused cache bytes remain independently live.
 * This is an isolated cold-producer fixture, not a complete game link.
 */
#include <avr/io.h>
#include "../src/sparse_config.h"
.section .bss
.global mux_hot_guard,spy_sparse_oam,mux_audio_guard
mux_hot_guard: .skip 416
spy_sparse_oam: .skip 256
mux_audio_guard: .skip 24
.global mux_prepare_kind,mux_prepare_control,mux_prepare_mask,mux_prepare_y
.global mux_prepare_status,mux_prepare_length
mux_prepare_kind: .skip 1
mux_prepare_control: .skip 1
mux_prepare_mask: .skip 1
mux_prepare_y: .skip 1
mux_prepare_status: .skip 1
mux_prepare_length: .skip 2
.section .noinit,"aw",@nobits
.global mux_prepare_cache,mux_prepare_workspace,mux_prepare_lut
mux_prepare_cache:
mux_prepare_workspace: .skip 1536+35
.balign 256
mux_prepare_lut: .skip 1025
.global mux_prepare_storage_end
mux_prepare_storage_end:
.section .text.main,"ax",@progbits
.global main,mux_prepare_ready,mux_prepare_run,mux_prepare_done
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
mux_prepare_ready:
    nop
mux_prepare_run:
    ldi r24,lo8(mux_prepare_workspace)
    ldi r25,hi8(mux_prepare_workspace)
    lds r22,mux_prepare_control
    lds r20,mux_prepare_mask
    lds r18,mux_prepare_y
    lds r19,mux_prepare_kind
    tst r19
    brne .Lmux_prepare_other
    call spy_mux_foreground
    rjmp .Lmux_prepare_complete
.Lmux_prepare_other:
    cpi r19,2
    breq .Lmux_prepare_background_field
.Lmux_prepare_background:
    call spy_mux_background_row
    rjmp .Lmux_prepare_complete
    /* Test-only full BG capture. Production can consume each row directly
     * into its interleaved record instead of retaining this plane.
     */
.Lmux_prepare_background_field:
    mov r3,r22
    mov r4,r20
    clr r8
    clr r6
    ldi r18,0x80
    mov r7,r18
.Lmux_prepare_background_loop:
    ldi r24,lo8(mux_prepare_workspace)
    ldi r25,hi8(mux_prepare_workspace)
    mov r22,r3
    mov r20,r4
    mov r18,r8
    call spy_mux_background_row
    tst r24
    brne .Lmux_prepare_complete
    movw r22,r6
    ldi r24,1
    ldi r20,lo8(mux_prepare_workspace+192)
    ldi r21,hi8(mux_prepare_workspace+192)
    ldi r18,64
    clr r19
    call SpiRamWriteFrom
    ldi r18,64
    add r6,r18
    adc r7,r1
    inc r8
    ldi r18,240
    cp r8,r18
    brne .Lmux_prepare_background_loop
    clr r24
    clr r22
    ldi r23,60
.Lmux_prepare_complete:
    sts mux_prepare_status,r24
    sts mux_prepare_length,r22
    sts mux_prepare_length+1,r23
mux_prepare_done:
    rjmp mux_prepare_run
