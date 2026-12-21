.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"

; ----------------------------------------------------------------------
; lib_rand - roll the RNG
	.export	lib_rand
lib_rand:
	lda	srand+0
	and	#%00000010
	sta	lib_rand_buffer
	lda	srand+1
	and	#%00000010
	eor	lib_rand_buffer ; if (!((srand[0] & 0x02) ^ (srand[1] & 0x02))) {
		clc
	beq	:+ ; } else {
		sec
	: ; }

	ror	srand+0
	ror	srand+1
	ror	srand+2
	ror	srand+3

	lda	srand+0
	rts
