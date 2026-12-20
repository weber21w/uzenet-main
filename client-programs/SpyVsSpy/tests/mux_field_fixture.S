/* Native MUXR2 input preparation and continuous field fixture. Plans remain
 * host test inputs; no production native planner/gameplay is claimed.
 */
#include <avr/io.h>
#include <defines.h>
#include "../src/sparse_config.h"
.section .bss
.global mux_field_kind,mux_field_phase,mux_field_status,mux_field_enabled,mux_header,mux_palette_scratch
mux_field_kind: .skip 1
mux_field_phase: .skip 1
mux_field_status: .skip 1
mux_field_enabled: .skip 1
mux_header: .skip 64
mux_palette_scratch: .skip 4
.macro MUX_EXPECT offset,value
    lds r18,mux_header+\offset
    cpi r18,\value
    SPARSE_FAR_NE .Lmux_bad_header
.endm
.section .text.main,"ax",@progbits
.global main,mux_field_ready,mux_field_run,mux_field_armed,mux_field_done,mux_field_reloading,mux_field_reloaded
main:
    cli
    sts render_lines_count,r1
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
mux_field_ready:
    nop
mux_field_run:
    lds r18,mux_field_kind
    cpi r18,1
    brne .Lmux_not_sample
    ldi r24,lo8(spy_packed_audio)
    ldi r25,hi8(spy_packed_audio)
    call spy_inline_output
    clr r24
    rjmp .Lmux_fixture_done
.Lmux_not_sample:
    cpi r18,2
    brne .Lmux_prepare_field
    lds r30,mux_field_phase
    call update_sound
    clr r24
    rjmp .Lmux_fixture_done
.Lmux_prepare_field:
    cli
    sts render_lines_count,r1
    ldi r24,1
    ldi r22,0
    ldi r23,0x80
    ldi r20,lo8(mux_header)
    ldi r21,hi8(mux_header)
    ldi r18,64
    clr r19
    call SpiRamReadInto
    MUX_EXPECT 0,'M'
    MUX_EXPECT 1,'U'
    MUX_EXPECT 2,'X'
    MUX_EXPECT 3,'R'
    MUX_EXPECT 4,2
    MUX_EXPECT 8,240
    MUX_EXPECT 9,0
    MUX_EXPECT 10,92
    MUX_EXPECT 11,0
    MUX_EXPECT 12,0
    MUX_EXPECT 13,6
    MUX_EXPECT 14,0
    MUX_EXPECT 15,4
    MUX_EXPECT 48,124
    MUX_EXPECT 49,0
    MUX_EXPECT 50,0x9f
    MUX_EXPECT 51,6
    MUX_EXPECT 52,0x23
    MUX_EXPECT 53,6
    lds r18,mux_header+54
    cpi r18,2
    SPARSE_FAR_HS .Lmux_bad_header
    sts mux_reload_required,r18
    ldi r24,1
    ldi r22,0
    ldi r23,0x58
    ldi r20,lo8(mux_header+16)
    ldi r21,hi8(mux_header+16)
    ldi r18,32
    clr r19
    call SpiRamWriteFrom
    ldi r24,lo8(mux_lut)
    ldi r25,hi8(mux_lut)
    lds r22,mux_header+6
    call spy_sparse_palette
    tst r24
    SPARSE_FAR_NE .Lmux_fixture_done
    ldi r16,0x40
    ldi r17,0x80
    ldi r18,15
    mov r13,r18
    ldi r18,lo8(mux_palette_bands)
    ldi r19,hi8(mux_palette_bands)
    movw r14,r18
.Lmux_unpack_band:
    ldi r24,1
    movw r22,r16
    ldi r20,lo8(mux_palette_scratch)
    ldi r21,hi8(mux_palette_scratch)
    ldi r18,4
    clr r19
    call SpiRamReadInto
    ldi r26,lo8(mux_palette_scratch)
    ldi r27,hi8(mux_palette_scratch)
    movw r28,r14
    ldi r20,4
    ldi r22,hi8(mux_lut)
.Lmux_unpack_byte:
    ld r18,X+
    ldi r21,4
.Lmux_unpack_selector:
    mov r19,r18
    andi r19,3
    add r19,r22
    st Y+,r19
    lsr r18
    lsr r18
    dec r21
    brne .Lmux_unpack_selector
    dec r20
    brne .Lmux_unpack_byte
    movw r14,r28
    subi r16,lo8(-4)
    sbci r17,hi8(-4)
    dec r13
    brne .Lmux_unpack_band
    ldi r24,0x9f
    sts mux_stream_pointer,r24
    ldi r24,0x86
    sts mux_stream_pointer+1,r24
    call spy_mux_cache_reset
    sts mux_reload_due,r1
    sts mux_field_status,r1
    sei
    ldi r24,2
    clr r25
    call WaitVsync
mux_field_armed:
    ldi r24,1
    sts mux_field_enabled,r24
    ldi r24,240
    sts render_lines_count,r24
    sei
.Lmux_fixture_wait:
    ldi r24,1
    clr r25
    call WaitVsync
    lds r18,mux_reload_due
    tst r18
    breq .Lmux_enable_check
    sts render_lines_count,r1
mux_field_reloading:
    call spy_mux_cache_reset
mux_field_reloaded:
    sts mux_reload_due,r1
    lds r18,sync_phase
    tst r18
    breq .Lmux_enable_check
    lds r18,sync_pulse
    cpi r18,SYNC_HSYNC_PULSES-10
    brsh .Lmux_enable_check
    lds r18,mux_reload_late
    inc r18
    sts mux_reload_late,r18
    ldi r24,1
    clr r25
    call WaitVsync
.Lmux_enable_check:
    lds r18,mux_field_enabled
    tst r18
    breq .Lmux_disable
    ldi r24,240
    sts render_lines_count,r24
    rjmp .Lmux_fixture_wait
.Lmux_disable:
    sts render_lines_count,r1
    rjmp .Lmux_fixture_wait
.Lmux_bad_header:
    ldi r24,2
.Lmux_fixture_done:
    sts mux_field_status,r24
mux_field_done:
    rjmp mux_field_run
