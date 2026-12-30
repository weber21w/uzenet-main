/*
 * Lock-free 512-byte streaming PCM mixer for UPETem.
 * Keeps exact HSYNC pulse timing (27-cycle body inside update_sound) while
 * streaming 15,734 Hz audio decoded from the UzeNet coprocessor APU.
 */

#include <avr/io.h>
#include <defines.h>

.global update_sound_buffer
.global update_sound_buffer_2
.global update_sound_buffer_fast
.global process_music
.global ProcessMusic
.global mix_pos
.global mix_buf
.global mix_bank
.global mix_rd_lo
.global mix_rd_hi
.global mix_wr_lo
.global mix_wr_hi
.global sound_enabled
.global update_sound
.global mixer
.global tr4_barrel_lo
.global tr4_barrel_hi
.global tr4_params

.section .bss

#if (PET_COPROC != 0)
; 256-byte aligned 512-byte circular FIFO (lo8(mix_buf) == 0)
.balign 256
mix_buf:       .space 512
#else
mix_buf:       .space 1
#endif

mix_pos:       .space 2
mix_bank:      .space 1
mix_block:     .space 1
#if (PET_COPROC != 0)
mix_rd_lo:     .space 1
mix_rd_hi:     .space 1
mix_wr_lo:     .space 1
mix_wr_hi:     .space 1
#endif
sound_enabled: .space 1

; Keep the kernel-facing state layout valid without linking the full sound
; engine (24 bytes total; tr4 fields at offsets 19..21).
mixer:
                .space 19
tr4_params:     .space 1
tr4_barrel_lo:  .space 1
tr4_barrel_hi:  .space 1
                .space 2

.section .text

process_music:
ProcessMusic:
	lds r24,mix_bank
	ldi r25,1
	eor r24,r25
	sts mix_bank,r24
	ret

update_sound_buffer:
update_sound_buffer_2:
update_sound_buffer_fast:
	ldi r16,0x80
	sts _SFR_MEM_ADDR(OCR2A),r16
	nop
	nop
	nop
	nop
	ret

update_sound:
	push r16
	push r17
	push r18
	push ZL

#if (PET_COPROC != 0)
	; Exact 27-cycle constant-time lock-free ring-buffer read -> OCR2A
	; (ZH is clobbered below by sync wait loop; caller already allows Z clobber)
	lds  ZL, mix_rd_lo              ; 2  (2)
	lds  r16, mix_rd_hi             ; 2  (4)
	lds  r17, mix_wr_lo             ; 2  (6)
	lds  r18, mix_wr_hi             ; 2  (8)
	cp   ZL, r17                    ; 1  (9)
	cpc  r16, r18                   ; 1 (10)
	breq 1f                         ; 1 not-taken / 2 taken
	ldi  ZH, hi8(mix_buf)           ; 1 (12)
	add  ZH, r16                    ; 1 (13)
	ld   r17, Z                     ; 2 (15)
	sts  _SFR_MEM_ADDR(OCR2A), r17  ; 2 (17)
	subi ZL, lo8(-1)                ; 1 (18)
	sbci r16, hi8(-1)               ; 1 (19)
	andi r16, 1                     ; 1 (20)
	sts  mix_rd_lo, ZL              ; 2 (22)
	sts  mix_rd_hi, r16             ; 2 (24)
	nop                             ; 1 (25)
	rjmp 2f                         ; 2 (27)
1:
	ldi  r17, 0x80                  ; 1 (13)
	sts  _SFR_MEM_ADDR(OCR2A), r17  ; 2 (15)
	rjmp .                          ; 2 (17)
	rjmp .                          ; 2 (19)
	rjmp .                          ; 2 (21)
	rjmp .                          ; 2 (23)
	rjmp .                          ; 2 (25)
	rjmp .                          ; 2 (27)
2:
#else
	ldi r16,0x80
	sts _SFR_MEM_ADDR(OCR2A),r16
	ldi ZL,8
	dec ZL
	brne .-4
#endif

	pop ZL
	pop r18
	pop r17
	pop r16

	sbrc ZL,0
	sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
	sbrs ZL,0
	rjmp .+2
	ret

	ldi ZH,20
	dec ZH
	brne .-4
	rjmp .

	sbrc ZL,1
	sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
	sbrs ZL,1
	rjmp .

	ret
