.include	"mem.i"

.include	"sound.i"

; ----------------------------------------------------------------------
	.export	apu_dey_32nd, apu_dey_fourth, apu_dey_half
apu_dey_32nd:
	tya
	lsr	a
	lsr	a
	lsr	a

apu_dey_fourth:
	lsr	a

apu_dey_half:
	lsr	a
	sta	apu_dividend
	tya
	sec
	sbc	apu_dividend
	rts
