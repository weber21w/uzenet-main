/* Isolated SPI BG + FG-refill multiplexing. Native split/compaction and LUT
 * prepare the displayed row; host supplies only test input/transport bytes.
 * No full-field scheduler or active cache publication is implied.
 */
#include <avr/io.h>
#include <defines.h>
#include "../src/apu_inline.h"
#include "../src/sparse_config.h"
#define VIDEO _SFR_IO_ADDR(DATA_PORT)
.section .bss
.global mux_lut,mux_workspace,mux_receive,spy_packed_palrow,spy_packed_audio
.global mux_length,mux_mask,mux_status,mux_spi_status,sync_pulse
mux_lut: .skip 1025
mux_workspace: .skip 278
mux_receive: .skip 48
spy_packed_palrow: .skip 16
spy_packed_audio: .skip 24
mux_length: .skip 1
mux_mask: .skip 1
mux_status: .skip 1
mux_spi_status: .skip 1
sync_pulse: .skip 1
.section .text.main,"ax",@progbits
.global main,mux_ready,mux_run,mux_armed,mux_done,mux_porch
main:
    cli
    ldi r24,255
    out _SFR_IO_ADDR(DDRC),r24
    sbi _SFR_IO_ADDR(DDRB),SYNC_PIN
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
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
mux_ready:
    nop
mux_run:
    sbi _SFR_IO_ADDR(PORTA),PA4
    in r18,_SFR_IO_ADDR(SPSR)
    in r18,_SFR_IO_ADDR(SPDR)
    ldi r24,lo8(mux_workspace)
    ldi r25,hi8(mux_workspace)
    lds r22,mux_length
    call spy_direct_split
    tst r24
    SPARSE_FAR_NE .Lmux_fixture_done
    ldi r24,lo8(mux_lut)
    ldi r25,hi8(mux_lut)
    lds r22,mux_mask
    call spy_sparse_palette
    tst r24
    SPARSE_FAR_NE .Lmux_fixture_done
    ldi r26,lo8(mux_workspace+256)
    ldi r27,hi8(mux_workspace+256)
    ldi r30,lo8(spy_packed_palrow)
    ldi r31,hi8(spy_packed_palrow)
    ldi r20,16
    ldi r19,hi8(mux_lut)
.Lmux_fixture_palettes:
    ld r18,X+
    add r18,r19
    st Z+,r18
    dec r20
    brne .Lmux_fixture_palettes
    ldi r30,lo8(mux_workspace+128)
    ldi r31,hi8(mux_workspace+128)
    ld r18,Z+
    ld r19,Z+
    ld r20,Z+
    ld r21,Z
    ldi r26,lo8(mux_workspace)
    ldi r27,hi8(mux_workspace)
    movw r28,r26
    ldi r16,32
.Lmux_fixture_compact:
    lsr r21
    ror r20
    ror r19
    ror r18
    brcc .Lmux_fixture_bg
    .rept 4
    ld r24,X+
    st Y+,r24
    .endr
    rjmp .Lmux_fixture_next
.Lmux_fixture_bg:
    adiw r26,4
.Lmux_fixture_next:
    dec r16
    brne .Lmux_fixture_compact
    ldi r24,1
    ldi r22,0
    ldi r23,0xe0
    call spy_sparse_prefetch_begin
    ldi r24,lo8(mux_workspace)
    ldi r25,hi8(mux_workspace)
    ldi r30,lo8(mux_receive)
    ldi r31,hi8(mux_receive)
mux_armed:
    clr r2
    call spy_mux_hsync
    call spy_mux_prefix
    call spy_mux_draw_line
mux_porch:
    .rept 26
    nop
    .endr
    in r24,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r1
    st Z+,r24
    sbi _SFR_IO_ADDR(PORTA),PA4
    in r24,_SFR_IO_ADDR(SPSR)
    sts mux_spi_status,r24
    clr r24
.Lmux_fixture_done:
    sts mux_status,r24
mux_done:
    rjmp mux_run
#include "data/sparse/mux-scanline.inc"
