/* Three independent SRAM-fed decoders: ADPCM4 music + two ADPCM2 voices.
 * One packed-byte fetch per line: music, fighter 0, music, fighter 1.
 * No SPI access or foreground decoder work. The stock VSYNC calls decode and
 * output too: nine samples on alternate half-lines, 262 per complete field. */
#include <avr/io.h>
#include <defines.h>
#if AUDIO_OUT_HSYNC_CYCLES != 240 || AUDIO_OUT_VSYNC_CYCLES != 240
#error Three-channel mixer requires the 240/240 cycle contract
#endif
#define PHASE _SFR_IO_ADDR(GPIOR2)
#define MUSIC _SFR_IO_ADDR(GPIOR0)
#define SFX0 _SFR_IO_ADDR(GPIOR1)
#define SYNC _SFR_IO_ADDR(SYNC_PORT)
.global update_sound,update_sound_buffer,update_sound_buffer_2,update_sound_buffer_fast,process_music,MixSound,sound_enabled
.section .bss
sound_enabled: .space 1
.section .text
process_music:
MixSound: ret
update_sound_buffer:
update_sound_buffer_fast:
 ldi ZL,6
1: dec ZL
 brne 1b
 nop
 nop
 ret
update_sound_buffer_2:
 ldi ZL,19
1: dec ZL
 brne 1b
 nop
 ret
.macro PAD N
 .if (\N)>=3
 ldi r19,((\N)/3)
1: dec r19
 brne 1b
 .endif
 .rept ((\N)%3)
 nop
 .endr
.endm
.macro DECODE NAME, STATE, ACC, DEST, PACK, BITS, SRAM=0, DEFER=0, EQ_GATE=0
 .if \SRAM
 lds r16,\PACK
 .else
 in r16,\PACK
 .endif
 .if \BITS==4
 mov ZL,r16
 andi ZL,15
 swap r16
 andi r16,15
 .else
 mov r17,r16
 andi r17,3
 lsr r16
 lsr r16
 .endif
 .if \SRAM
 sts \PACK,r16
 .else
 out \PACK,r16
 .endif
 .if \BITS==4
 lds r18,\STATE
 or ZL,r18
 ldi ZH,hi8(audio_music_delta)
 .else
 lds ZL,\STATE
 lsl ZL
 ldi ZH,hi8(audio_aux_delta)
 adc ZH,r1
 or ZL,r17
 .endif
 lpm r0,Z
 .if \BITS==4
 inc ZH
 .else
 subi ZH,-2
 .endif
 lpm r18,Z
 .if \EQ_GATE
 sbrc r19,0
 sbi SYNC,SYNC_PIN
 .endif
 sts \STATE,r18
 lds \DEST,\ACC
 .if !\DEFER
 add \DEST,r0
 sts \ACC,\DEST
 .endif
.endm
.macro DECODE_ALL
 DECODE music,spiram_adpcm_music_adpcm_state,spiram_adpcm_music_accumulator,r20,MUSIC,4
 DECODE aux,spiram_adpcm_sfx_adpcm_state,spiram_adpcm_sfx_accumulator,r21,SFX0,2,0,0,1
 DECODE aux,spiram_adpcm_sfx_adpcm_state+1,spiram_adpcm_sfx_accumulator+1,r22,audio_sfx_packed1,2,1,1
.endm
/* T marks an empty ring; ZL preserves the tail, r17 the next packed byte.
 * Prefetch is read-only. Commit below checks active/pending publication. */
.macro PREFETCH HEAD,TAIL,RING
 lds r18,\TAIL
 lds r16,\HEAD
 cp r18,r16
 breq .Lempty\@
 mov ZL,r18
 ldi ZH,0
 subi ZL,lo8(-(\RING))
 sbci ZH,hi8(-(\RING))
 ld r17,Z
 clt
 rjmp .Lprefetched\@
.Lempty\@:
 set
 clr r17
 /* Keep the invocation's sync mode in r19 through the empty-ring path. */
 .rept 3
 rjmp .
 .endr
.Lprefetched\@:
 mov ZL,r18
.endm
.macro SCALE DEST,VOL
 lds r18,\VOL
 mul \DEST,r18
 mov \DEST,r1
 lsr r18
 sub \DEST,r18
 subi \DEST,128
.endm
audio_mix_three:
 SCALE r20,spiram_adpcm_music_volume
 SCALE r21,spiram_adpcm_sfx_volume
 SCALE r22,spiram_adpcm_sfx_volume+1
 clr r1
 clr r19
 add r20,r21
 adc r19,r1
 add r20,r22
 adc r19,r1
 dec r19
 tst r19
 breq 1f
 ldi r20,255
 sbrc r19,7
 clr r20
2: sts _SFR_MEM_ADDR(OCR2A),r20
 ret
1: rjmp 2b
.macro COMMIT_TAIL TAIL,SIZE,PACK,SRAM=0
 mov r18,ZL
 inc r18
 cpi r18,\SIZE
 brne 1f
 clr r18
1: sts \TAIL,r18
 .if \SRAM
 sts \PACK,r17
 .else
 out \PACK,r17
 .endif
.endm
/* All post workers are padded to the same linked instruction budget. */
audio_commit_music:
 brts .Lm_empty
 lds r16,spiram_adpcm_music_active
 tst r16
 breq .Lm_inactive
 lds r16,audio_music_reset_pending
 tst r16
 breq .Lm_regular
 lds r16,audio_music_reset_at
 cp ZL,r16
 brne .Lm_other
 sts spiram_adpcm_music_adpcm_state,r1
 ldi r16,128
 sts spiram_adpcm_music_accumulator,r16
 sts audio_music_reset_pending,r1
 ldi r16,1
 sts spiram_adpcm_music_boundary_pending,r16
 PAD 2
 rjmp .Lm_commit
.Lm_other: PAD 11
 rjmp .Lm_commit
.Lm_regular: PAD 15
 rjmp .Lm_commit
.Lm_commit:
 COMMIT_TAIL audio_music_tail,192,MUSIC
 ret
.Lm_inactive: PAD 29
 ret
.Lm_empty:
 lds r16,spiram_adpcm_music_active
 tst r16
 breq .Lm_empty_idle
 lds r16,audio_music_eof
 tst r16
 breq .Lm_starved
 sts spiram_adpcm_music_active,r1
 sts spiram_adpcm_music_volume,r1
 PAD 21
 ret
.Lm_starved:
 ldi r16,1
 sts audio_music_underruns,r16
 PAD 21
 ret
.Lm_empty_idle: PAD 28
 ret
.macro SFX_COMMIT SLOT,PACK,SRAM=0
 brts .Ls_empty\@
 lds r16,spiram_adpcm_sfx_active+\SLOT
 tst r16
 breq .Ls_inactive\@
 cpi r16,2
 brne .Ls_regular\@
 sts spiram_adpcm_sfx_adpcm_state+\SLOT,r1
 ldi r16,128
 sts spiram_adpcm_sfx_accumulator+\SLOT,r16
 ldi r16,1
 sts spiram_adpcm_sfx_active+\SLOT,r16
 lds r16,spiram_adpcm_sfx_pending_volume+\SLOT
 sts spiram_adpcm_sfx_volume+\SLOT,r16
 rjmp .Ls_commit\@
.Ls_regular\@: PAD 11
 rjmp .Ls_commit\@
.Ls_commit\@:
 COMMIT_TAIL audio_sfx_tail+\SLOT,96,\PACK,\SRAM
 PAD (6-\SRAM)
 ret
.Ls_inactive\@: PAD 29
 ret
.Ls_empty\@:
 lds r16,spiram_adpcm_sfx_active+\SLOT
 cpi r16,1
 brne .Ls_empty_idle\@
 lds r16,audio_sfx_eof+\SLOT
 tst r16
 breq .Ls_starved\@
 sts spiram_adpcm_sfx_active+\SLOT,r1
 sts spiram_adpcm_sfx_volume+\SLOT,r1
 PAD 21
 ret
.Ls_starved\@:
 ldi r16,1
 sts audio_sfx_underruns+\SLOT,r16
 PAD 21
 ret
.Ls_empty_idle\@: PAD 28
 ret
.endm
audio_commit_sfx0: SFX_COMMIT 0,SFX0
audio_commit_sfx1: SFX_COMMIT 1,audio_sfx_packed1,1
.macro RETURN_NORMAL
 pop r22
 clr r1
 pop r21
 pop r20
 pop r19
 pop r18
 pop r17
 pop r16
 ret
.endm
.macro PHASE_BODY HEAD,TAIL,RING,WORKER
 PREFETCH \HEAD,\TAIL,\RING
 /* Only an HSYNC call (r19 bit 1) owns this edge. */
 nop
 sbrc r19,1
 sbi SYNC,SYNC_PIN
 add r22,r0
 sts spiram_adpcm_sfx_accumulator+1,r22
 rcall audio_mix_three
 rcall \WORKER
 rjmp audio_return_normal
.endm
audio_phase_music: PHASE_BODY audio_music_head,audio_music_tail,audio_music_ring,audio_commit_music
audio_phase_sfx0: PHASE_BODY audio_sfx_head,audio_sfx_tail,audio_sfx_ring,audio_commit_sfx0
audio_phase_sfx1: PHASE_BODY audio_sfx_head+1,audio_sfx_tail+1,audio_sfx_ring+96,audio_commit_sfx1
audio_return_normal: RETURN_NORMAL
audio_phase_table:
 jmp audio_phase_music
 jmp audio_phase_sfx0
 jmp audio_phase_music
 jmp audio_phase_sfx1
update_sound:
 push r16
 push r17
 push r18
 push r19
 push r20
 push r21
 push r22
 clr r1
 mov r19,ZL
 /* All phases decode the same three lanes. Move this before dispatch rather
  * than emitting three copies; instruction count and sync-edge timing match. */
 DECODE_ALL
 /* Serration (mode 4) has no software edge. Balance its missing cycle so
  * OCR2A is written at the same offset in all three modes. */
 sbrc r19,2
 rjmp .
 in r16,PHASE
 inc r16
 andi r16,3
 out PHASE,r16
 ldi ZL,lo8(pm(audio_phase_table))
 ldi ZH,hi8(pm(audio_phase_table))
 lsl r16
 add ZL,r16
 adc ZH,r1
 ijmp
/* 28-cycle stock half-duplex UART poll, then restore the zero register.
 * Called in video blank time, never inside the audio decoder. Clobbers
 * r0/r18/Z and flags; the caller owns their save/restore. 33 cycles with RET. */
.global WolfUart_poll
WolfUart_poll:
	lds   r0,      _SFR_MEM_ADDR(UCSR0A)	;2
	sbrs  r0,      RXC0			;3/4 Rx Data in?
	rjmp  wolf_uart_tx_check			;5 No? See if we can Tx
	rjmp  wolf_uart_rx_in			;6 Yes? Skip Tx to keep up with Rx

wolf_uart_rx_in:					;6
	ldi   ZL,    lo8(uart_rx_buf)		;7
	ldi   ZH,    hi8(uart_rx_buf)		;8
	lds   r18,   uart_rx_head		;10

	clr   r1				;11
	add   ZL,    r18			;12
	adc   ZH,    r1				;13
	inc   r18				;14
	andi  r18,   (UART_RX_BUFFER_SIZE - 1)	;15 Wrap

	lds   r0,    _SFR_MEM_ADDR(UDR0)	;17
	st    Z,     r0				;19
	sts   uart_rx_head, r18			;21
	lpm   ZL,    Z				;24 ...
	rjmp  .					;26 ...
	rjmp  wolf_uart_end				;28

wolf_uart_tx_check:					;5
	; The audio multiply leaves r1 nonzero. Do not use it as a zero register.
	; Same six-cycle pointer calculation as the vsync mixer, even across pages.
	lds   r18,   uart_tx_tail		;7
	mov   ZL,    r18			;8
	ldi   ZH,    0			;9
	subi  ZL,    lo8(-(uart_tx_buf))	;10
	sbci  ZH,    hi8(-(uart_tx_buf))	;11

	lds   r0,    _SFR_MEM_ADDR(UCSR0A)	;13

	lds   r1,    uart_tx_head		;15
	cp    r1,    r18     			;16 Is there any data in the buffer to send?
	sbrs  r0,    UDRE0			;17/18 Data can be sent?
	rjmp  wolf_uart_tx_wt			;19
	brne  wolf_uart_tx_out			;20

wolf_uart_tx_wt:					;19
	nop					;20
	lpm   ZL,    Z				;23
	lpm   ZL,    Z				;26
	rjmp  wolf_uart_end				;28

wolf_uart_tx_out:					;20
	ld    r0,    Z				;22
	sts   _SFR_MEM_ADDR(UDR0), r0		;24
	inc   r18				;25
	andi  r18,   (UART_TX_BUFFER_SIZE - 1)	;26 Wrap
	sts   uart_tx_tail, r18			;28

wolf_uart_end:					;28
 clr r1
 ret
#include "generated/three_luts.inc"
