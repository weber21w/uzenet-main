.include	"sys/ctrl.i"

.include	"mem.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
	.export	lib_joypad_wrap_press
lib_joypad_wrap_prev:		.byte	0, 0
lib_joypad_wrap_press:		.byte	0, 0
lib_joypad_wrap_debounce:	.byte	0, 0
; ----------------
; lib_jopad_read_wrap - wrapper for FDS joypad handling
	.export	lib_joypad_read_wrap
lib_joypad_read_wrap:
	lda	joypad_p1h_b
	sta	lib_joypad_wrap_prev
	lda	joypad_p2h_b
	sta	lib_joypad_wrap_prev+1
	jsr	fdsbios_joypad_read
	ldx	#CTRL_COUNT-1
	: ; for () {
		lda	joypad_press_b, x
		sta	lib_joypad_wrap_press, x
		ldy	#32
		lda	joypad_held_b, x
		cmp	lib_joypad_wrap_prev, x
		bne	:+
		dec	lib_joypad_wrap_debounce, x
		bne	:++ ; if () {
			; if () {
				sta	lib_joypad_wrap_press, x
				ldy	#4
			: ; }

			tya
			sta	lib_joypad_wrap_debounce, x
		: ; }

		dex
		bpl	:---
	; }

	rts
