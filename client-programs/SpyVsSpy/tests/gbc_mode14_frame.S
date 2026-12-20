/* Original-ROM frame fixture for the unmodified Mode14 SPI scanout.
 * Native AVR assembly only. This displays one source picture; no gameplay
 * or SM83 interpreter runs on the AVR, and no executable flash is rewritten. */
#include <avr/io.h>
#include <defines.h>
.section .bss
.global attributes,live_enabled,live_busy,live_missed,live_frames
attributes: .skip 360
live_enabled: .skip 1
live_busy: .skip 1
live_missed: .skip 1
live_frames: .skip 2
gbc_frame_buffer: .skip 32
.section .progmem.gbc_frame,"a",@progbits
gbc_frame_pixels: .incbin "../data/gbc/reference/demo-000.m14-frame.bin"
gbc_frame_palette: .incbin "../data/gbc/reference/demo-000.m14-palette.bin"
gbc_frame_attributes: .incbin "../data/gbc/reference/demo-000.m14-attributes.bin"
.section .text.InitializeVideoMode,"ax",@progbits
.global InitializeVideoMode,VideoModeVsync
InitializeVideoMode:
    sts render_lines_count,r1
VideoModeVsync:
    ret
.section .text.main,"ax",@progbits
.global main,gbc_m14_ready,gbc_m14_running
main:
    cli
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
    ldi r30,lo8(gbc_frame_palette)
    ldi r31,hi8(gbc_frame_palette)
    ldi r26,lo8(live_palette)
    ldi r27,hi8(live_palette)
    ldi r18,128
.Lpalette:
    lpm r19,Z+
    st X+,r19
    dec r18
    brne .Lpalette
    ldi r26,lo8(attributes)
    ldi r27,hi8(attributes)
    ldi r24,lo8(360)
    ldi r25,hi8(360)
.Lattributes:
    lpm r19,Z+
    st X+,r19
    sbiw r24,1
    brne .Lattributes
    ldi r30,lo8(gbc_frame_pixels)
    ldi r31,hi8(gbc_frame_pixels)
    ldi r18,lo8(360)
    mov r12,r18
    ldi r18,hi8(360)
    mov r13,r18
    clr r14
    ldi r18,0x20
    mov r15,r18
.Lframe_chunk:
    ldi r26,lo8(gbc_frame_buffer)
    ldi r27,hi8(gbc_frame_buffer)
    ldi r18,32
.Lframe_byte:
    lpm r19,Z+
    st X+,r19
    dec r18
    brne .Lframe_byte
    ldi r24,1
    movw r22,r14
    ldi r20,lo8(gbc_frame_buffer)
    ldi r21,hi8(gbc_frame_buffer)
    ldi r18,32
    clr r19
    call SpiRamWriteFrom
    ldi r18,32
    add r14,r18
    adc r15,r1
    ldi r18,1
    sub r12,r18
    sbc r13,r1
    mov r18,r12
    or r18,r13
    brne .Lframe_chunk
gbc_m14_ready:
    ldi r18,1
    sts live_enabled,r18
    ldi r18,144
    sts render_lines_count,r18
    sei
gbc_m14_running:
    rjmp gbc_m14_running
