.include	"mem.i"
.include	"mem_low.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; lib_rand_b - roll the RNG
	.export	lib_rand_b
lib_rand_b:
	lda	srand_b+0
	and	#%00000010
	sta	lib_rand_buffer
	lda	srand_b+1
	and	#%00000010
	eor	lib_rand_buffer ; if (!((srand[0] & 0x02) ^ (srand[1] & 0x02))) {
		clc
	beq	:+ ; } else {
		sec
	: ; }

	ror	srand_b+0
	ror	srand_b+1
	ror	srand_b+2
	ror	srand_b+3

	lda	srand_b+0
	rts
