.include	"sys/ctrl.i"

.include	"mem.i"

.include	"joypad.i"

; ----------------------------------------------------------------------
; joypad_read - read the joypad state into memory
	.export	joypad_read
joypad_read:
	ldx	#CTRL_COUNT-1
	stx	CTRL0
	dex
	txa
	sta	CTRL0
	jsr	joypad_read_do
	inx
; ----------------
; joypad_read_do - do the hardware joypad read cycle
joypad_read_do:
	ldy	#CTRL_BIT_COUNT
	: ; for (bit of byte) {
		pha
		lda	CTRL, x
		sta	joypad_bits
		lsr	a
		ora	joypad_bits
		lsr	a
		pla
		rol	a
		dey
		bne	:-
	; }

	stx	joypad_bits
	asl	joypad_bits
	ldx	joypad_bits
	ldy	joypad_press, x
	sty	joypad_bits
	sta	joypad_press, x
	sta	joypad_held, x
	and	#joypad_button::all
	bpl	:+
	bit	joypad_bits
	bpl	:+ ; if ((held & face_a) && (pressed & face_a)) {
		and	#<~joypad_button::face_a
		sta	joypad_held, x
	: ;}

	rts
