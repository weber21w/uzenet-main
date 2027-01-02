/* Constant-cycle 3-channel procedural Uzebox SFX mixer + HSYNC UART drainer.
 * Replaces the 66 idle NOP cycles on regular HSYNC scanlines (~15.7 kHz) with
 * two 16-bit square oscillators + a 16-bit Galois LFSR noise generator writing
 * Timer2 PWM (OCR2A). Exact timing matches the original raster: HSYNC 135 /
 * EQ 66 cycles, zero branch jitter. No music or sound samples are embedded. */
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
.global sfx_t1_lo,sfx_t1_hi,sfx_t1_inc_lo,sfx_t1_inc_hi,sfx_t1_vol
.global sfx_t2_lo,sfx_t2_hi,sfx_t2_inc_lo,sfx_t2_inc_hi,sfx_t2_vol
.global sfx_lfsr_lo,sfx_lfsr_hi,sfx_n_vol
sfx_t1_lo: .space 1
sfx_t1_hi: .space 1
sfx_t1_inc_lo: .space 1
sfx_t1_inc_hi: .space 1
sfx_t1_vol: .space 1
sfx_t2_lo: .space 1
sfx_t2_hi: .space 1
sfx_t2_inc_lo: .space 1
sfx_t2_inc_hi: .space 1
sfx_t2_vol: .space 1
sfx_lfsr_lo: .space 1
sfx_lfsr_hi: .space 1
sfx_n_vol: .space 1
.section .text
.global InitSound,process_music,update_sound
.global update_sound_buffer,update_sound_buffer_2,update_sound_buffer_fast
InitSound:
    ldi r24,128
    sts _SFR_MEM_ADDR(OCR2A),r24
    ldi r24,1
    sts sfx_lfsr_lo,r24
    ldi r24,0xac
    sts sfx_lfsr_hi,r24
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
    /* Exactly 66 constant cycles (0 branch jitter): 2 tones + 16-bit LFSR. */
    push r16
    push r17
    /* Tone 1 (18 cycles) */
    lds ZL,sfx_t1_lo
    lds r0,sfx_t1_inc_lo
    add ZL,r0
    sts sfx_t1_lo,ZL
    lds ZL,sfx_t1_hi
    lds r0,sfx_t1_inc_hi
    adc ZL,r0
    sts sfx_t1_hi,ZL
    lds r16,sfx_t1_vol
    sbrs ZL,7
    neg r16
    /* Tone 2 (19 cycles) */
    lds ZL,sfx_t2_lo
    lds r0,sfx_t2_inc_lo
    add ZL,r0
    sts sfx_t2_lo,ZL
    lds ZL,sfx_t2_hi
    lds r0,sfx_t2_inc_hi
    adc ZL,r0
    sts sfx_t2_hi,ZL
    lds r17,sfx_t2_vol
    sbrs ZL,7
    neg r17
    add r16,r17
    /* 16-bit Galois LFSR noise, poly 0xB400 (17 cycles) */
    lds ZL,sfx_lfsr_lo
    lds ZH,sfx_lfsr_hi
    lsr ZH
    ror ZL
    sbc r17,r17
    andi r17,0xb4
    eor ZH,r17
    sts sfx_lfsr_lo,ZL
    sts sfx_lfsr_hi,ZH
    lds r17,sfx_n_vol
    sbrs ZL,0
    neg r17
    /* Mix [-126..126] -> [2..254] & write PWM DAC (4 cycles) */
    add r16,r17
    subi r16,128
    sts _SFR_MEM_ADDR(OCR2A),r16
    pop r17
    pop r16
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
