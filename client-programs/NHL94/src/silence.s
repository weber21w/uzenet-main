/* Silent fixed-cycle sound hook also drains the UART at every scanline.
 * Standard transport at high baud is capped to one byte per worker batch.
 * Cost matches the borrowed SuperSmashTV raster: HSYNC 135 / EQ 66 cycles.
 * Only caller-saved r0/Z are used. No music or sound samples are embedded. */
#include <avr/io.h>
#include <defines.h>
.section .bss
.balign 256
.global nhl_rx,nhl_rx_head,nhl_rx_tail,nhl_uart_faults
nhl_rx: .space 128
nhl_rx_head: .space 1
nhl_rx_tail: .space 1
nhl_uart_faults: .space 1
.global sound_enabled,mixer
sound_enabled: .space 1
mixer: .space 1
.section .text
.global InitSound,process_music,update_sound
.global update_sound_buffer,update_sound_buffer_2,update_sound_buffer_fast
InitSound:
    ldi r24,128
    sts _SFR_MEM_ADDR(OCR2A),r24
    ret
process_music:
update_sound_buffer:
update_sound_buffer_2:
update_sound_buffer_fast:
    ret
update_sound:
    sbrc ZL,0
    rjmp .Lpre
    sbrs ZL,1
    rjmp .Leq
    rcall .Lrx
    .rept 66
    nop
    .endr
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    nop
    nop
    ret
.Lpre:
    rcall .Lrx
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    ret
.Leq:
    rcall .Lrx
    ret
/* Exactly 54 cycles including RET, with and without RXC. */
.Lrx:
    lds r0,_SFR_MEM_ADDR(UCSR0A)
    sbrs r0,RXC0
    rjmp .Lempty
    lds ZL,nhl_uart_faults
    sbrc r0,DOR0
    inc ZL
    sts nhl_uart_faults,ZL
    lds r0,_SFR_MEM_ADDR(UDR0)
    lds ZL,nhl_rx_head
    ldi ZH,hi8(nhl_rx)
    st Z,r0
    inc ZL
    andi ZL,127
    sts nhl_rx_head,ZL
    .rept 29
    nop
    .endr
    ret
.Lempty:
    .rept 45
    nop
    .endr
    ret
