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

#if JNB_AUDIO
.equ JNB_UNDERRUNS,_SFR_IO_ADDR(OCR0B) /* timer 0 uses only OCR0A */
.global jnb_audio_underruns            /* its data address, for the tools */
.equ jnb_audio_underruns,0x800000+_SFR_MEM_ADDR(OCR0B)
/*
 * Sound and UART service for one line, equalizing lines included, so all 262
 * lines of a field play a sample. The sync decision stays at clock 59 and the
 * hsync path at 135, as in the stock mixer; two UART slots fill the time that
 * used to be padding. A 256-byte SRAM ring holds up to 255 samples.
 */
update_sound:
    push r16                         /* 2 */
    push r17                         /* 4 */
    push r18                         /* 6 */
    mov r0,ZL                        /* 7: sync edge flags */
    in r16,_SFR_IO_ADDR(GPIOR1)      /* 8: previous sample */
    nop                              /* 9 */
    sts _SFR_MEM_ADDR(OCR2A),r16     /* 11 */
    rcall jnb_uart_slot              /* 57 */
    rjmp .                           /* 59 */

    /* Stock VSYNC sync edge. */
    sbrc r0,0
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN

.global jnb_audio_tick
.global jnb_audio_tick_end
jnb_audio_tick:                      /* 65 clocks to jnb_audio_tick_end */
    rcall jnb_uart_slot              /* 46 */
    in ZL,_SFR_IO_ADDR(GPIOR0)       /* 47 */
    lds r17,jnb_audio_write          /* 49 */
    cp ZL,r17                        /* 50 */
    breq .Ljnb_audio_empty           /* 51 / 52 */
    ldi ZH,hi8(jnb_audio_ring)       /* 52: page aligned */
    ld r17,Z                         /* 54 */
    out _SFR_IO_ADDR(GPIOR1),r17     /* 55 */
    inc ZL                           /* 56 */
    out _SFR_IO_ADDR(GPIOR0),ZL      /* 57 */
    nop                              /* 58 */
.Ljnb_audio_played:
    mov ZL,r0                        /* 59 */
    pop r18                          /* 61 */
    pop r17                          /* 63 */
    pop r16                          /* 65 */
jnb_audio_tick_end:

    sbrc ZL,1
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    sbrs ZL,1
    rjmp .
    ret

.Ljnb_audio_empty:                   /* 52: hold the last sample */
    in ZL,JNB_UNDERRUNS              /* 53 */
    inc ZL                           /* 54 */
    out JNB_UNDERRUNS,ZL             /* 55 */
    nop                              /* 56 */
    rjmp .Ljnb_audio_played          /* 58 */

#if UART
#include "jnbStream.inc"
#else
jnb_uart_slot:                       /* 3 */
    ldi ZL,13                        /* 4 */
1:  dec ZL
    brne 1b                          /* 42 */
    ret                              /* 46 */
#endif

#else /* !JNB_AUDIO */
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

    ldi  r16,128                     /* 9 */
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
    ldi r17,3
1:  dec r17
    brne 1b
    nop
#else
    ldi  r17,13                      /* 12 */
1:  dec  r17                         /* 13*1 */
    brne 1b                          /* 12*2 + final 1 */
    nop                              /* body through here = 51 clocks */
#endif


    pop ZL                           /* 53 */
    pop r18                          /* 55 */
    pop r17                          /* 57 */
    pop r16                          /* 59 */

    /* Stock VSYNC sync edge. */
    sbrc ZL,0
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    sbrs ZL,0
    rjmp .Ljnb_no_audio_tick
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

.Ljnb_no_audio_tick:
    ldi ZH,20
2:  dec ZH
    brne 2b
    rjmp .

    sbrc ZL,1
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    sbrs ZL,1
    rjmp .
    ret
#endif /* JNB_AUDIO */
