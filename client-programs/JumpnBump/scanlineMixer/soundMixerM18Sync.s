/*
 * Video Mode 18 timing-only custom mixer.
 *
 * This deliberately reproduces the hardware-proven stock VSYNC mixer's
 * 135-cycle HSync / 68-cycle EQ timing without allocating its 524-byte
 * double buffer.  Pass133/134 proved that substituting the MegaBomber
 * 224-cycle scanline mixer as the kernel update_sound breaks this custom
 * video shell, even before audio playback is useful.
 *
 * Pass177 uses this while validating the SD->4MB-SPI audio loader.  The
 * later Mode-18 ADPCM player must preserve this external update_sound timing.
 */
#include <avr/io.h>
#include <defines.h>

#if AUDIO_OUT_HSYNC_CYCLES != 135
#error M18 sync mixer requires AUDIO_OUT_HSYNC_CYCLES=135
#endif
#if AUDIO_OUT_VSYNC_CYCLES != 68
#error M18 sync mixer requires AUDIO_OUT_VSYNC_CYCLES=68
#endif

.global update_sound_buffer
.global update_sound_buffer_2
.global update_sound_buffer_fast
.global process_music
.global update_sound
.global MixSound
.global sound_enabled

.section .bss
sound_enabled: .space 1

.section .text

/* Kernel compatibility hooks.  No stock channel engine is linked. */
process_music:
#if JNB_AUDIO
    jmp JnbAudioService
#endif
MixSound:
    ret

update_sound_buffer:
update_sound_buffer_fast:
    ldi ZL,6
1:  dec ZL
    brne 1b
    nop
    nop
    ret

update_sound_buffer_2:
    ldi ZL,19
1:  dec ZL
    brne 1b
    nop
    ret

/*
 * Match soundMixerVsyncControl.s instruction timing exactly at the sync
 * decision point.  The stock routine reaches its first SBRC 59 clocks after
 * entry.  Four PUSHes are 8 clocks and four POPs are 8; this body consumes
 * 43 clocks between them while holding the DAC at unsigned silence (128).
 */
update_sound:
    push r16                         /* 2 */
    push r17                         /* 4 */
    push r18                         /* 6 */
    push ZL                          /* 8 */

#if JNB_AUDIO
    in r16,_SFR_IO_ADDR(GPIOR1)       /* 9: previous decoded sample */
#else
    ldi  r16,128                     /* 9 */
#endif
    sts  _SFR_MEM_ADDR(OCR2A),r16   /* 11 */
#if UART
	lds   r16,      _SFR_MEM_ADDR(UCSR0A)	;2
	sbrs  r16,      RXC0			;3/4 Rx Data in?
	rjmp  .Ljnb_uart_tx_check		;5 No? See if we can Tx
	in    r16,      _SFR_IO_ADDR(GPIOR2)	;5 Bit0=1 -> HSync UART RX active
	sbrs  r16,      0			;6/7
	rjmp  .Ljnb_uart_rx_skip		;8 Direct high-baud mode owns UDR0

.Ljnb_uart_rx_in:				;7
	lds   r18,uart_rx_head			;9
	mov   ZL,r18				;10
	ldi   ZH,0				;11
	subi  ZL,lo8(-(uart_rx_buf))		;12
	sbci  ZH,hi8(-(uart_rx_buf))		;13
	inc   r18				;14
	andi  r18,   (UART_RX_BUFFER_SIZE - 1)	;15 Wrap

	lds   r16,    _SFR_MEM_ADDR(UDR0)	;17
	st    Z,     r16			;19
	sts   uart_rx_head, r18			;21
    /* Stop the sender inside HSync, before foreground can run again. Leave
     * fifteen free slots for the 12-byte PA7 batch cap (tail 13) + hardware 2. */
    lds r16,uart_rx_tail			;23
    sub r16,r18					;24
    andi r16,(UART_RX_BUFFER_SIZE-1)		;25
    cpi r16,17					;26
    brsh .Ljnb_uart_rx_room			;27(lo)/28(sh)
    cbi _SFR_IO_ADDR(DDRA),7			;29
    nop						;30
.Ljnb_uart_end:					;30
#if !JNB_AUDIO
    ldi r17,3
1:  dec r17
    brne 1b
    nop
#endif
#else
    ldi  r17,(13 - (4 * JNB_AUDIO))                      /* 12 */
1:  dec  r17                         /* 13*1 */
    brne 1b                          /* 12*2 + final 1 */
    nop                              /* body through here = 51 clocks */
#endif

#if JNB_AUDIO
    /* Ten clocks with UART, twelve without. The final CP flags
     * survive POP/SBRC/SBI to the normal-line decoder's first BREQ. */
    in ZL,_SFR_IO_ADDR(GPIOR0)
    ldi ZH,0
    subi ZL,lo8(-(jnb_audio_ring))
    sbci ZH,hi8(-(jnb_audio_ring))
    ld r0,Z
#if !UART
    nop
#endif
    in r16,_SFR_IO_ADDR(GPIOR0)
    lds r17,jnb_audio_write
#if !UART
    nop
#endif
    cp r16,r17
#endif

    pop ZL                           /* 53 */
    pop r18                          /* 55 */
    pop r17                          /* 57 */
    pop r16                          /* 59 */

    /* Byte-for-byte stock VSYNC sync tail. */
    sbrc ZL,0
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    sbrs ZL,0
#if JNB_AUDIO
    rjmp jnb_audio_tick
#else
    rjmp .Ljnb_no_audio_tick
#endif
    ret

#if UART
.Ljnb_uart_rx_skip:				;8
	ldi   r17,   6				;9
1:	dec   r17				;9 + 6*3 - 1 = 26
	brne  1b
	nop					;27
	nop					;28
.Ljnb_uart_rx_room:				;28
	rjmp  .Ljnb_uart_end			;30

.Ljnb_uart_tx_check:				;5
	lds   r18,   uart_tx_tail		;7
	mov   ZL,    r18			;8
	ldi   ZH,    0				;9
	subi  ZL,    lo8(-(uart_tx_buf))	;10
	sbci  ZH,    hi8(-(uart_tx_buf))	;11
	lds   r16,   _SFR_MEM_ADDR(UCSR0A)	;13
	lds   r17,   uart_tx_head		;15
	cp    r17,   r18			;16
	sbrs  r16,   UDRE0			;17/18
	rjmp  .Ljnb_uart_tx_wt			;19
	brne  .Ljnb_uart_tx_out			;20

.Ljnb_uart_tx_wt:				;19
	nop					;20
	lpm   ZL,    Z				;23
	lpm   ZL,    Z				;26
	nop					;27
	nop					;28
	rjmp  .Ljnb_uart_end			;30

.Ljnb_uart_tx_out:				;20
	ld    r16,   Z				;22
	sts   _SFR_MEM_ADDR(UDR0), r16		;24
	inc   r18				;25
	andi  r18,   (UART_TX_BUFFER_SIZE - 1)	;26
	sts   uart_tx_tail, r18			;28
	rjmp  .Ljnb_uart_end			;30
#endif

#if JNB_AUDIO
#include "jnbAudioTick.inc"
#else
.Ljnb_no_audio_tick:
    ldi ZH,20
2:  dec ZH
    brne 2b
#endif
    rjmp .

    sbrc ZL,1
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    sbrs ZL,1
    rjmp .
    ret
