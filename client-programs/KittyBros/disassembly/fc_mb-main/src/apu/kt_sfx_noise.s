.include	"sys/cpu.i"
.include	"sys/apu.i"

.include	"mem.i"
.include	"mem_low.i"
.include	"sound.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
kt_apu_sfx_noise_a_data:
	.byte	(0<<BITS_IN_NIBBLE)|(noise_period::B8<<0)
	.byte	(1<<BITS_IN_NIBBLE)|(noise_period::B8<<0)
	.byte	(2<<BITS_IN_NIBBLE)|(noise_period::B8<<0)
	.byte	(2<<BITS_IN_NIBBLE)|(noise_period::B8<<0)
	.byte	(2<<BITS_IN_NIBBLE)|(noise_period::B8<<0)
	.byte	(3<<BITS_IN_NIBBLE)|(noise_period::B8<<0)
	.byte	(3<<BITS_IN_NIBBLE)|(noise_period::B8<<0)
	.byte	(5<<BITS_IN_NIBBLE)|(noise_period::B8<<0)
	.byte	(5<<BITS_IN_NIBBLE)|(noise_period::B8<<0)
	.byte	(7<<BITS_IN_NIBBLE)|(noise_period::B8<<0)
	.byte	(9<<BITS_IN_NIBBLE)|(noise_period::B8<<0)
	.byte	(11<<BITS_IN_NIBBLE)|(noise_period::B8<<0)
	.byte	(15<<BITS_IN_NIBBLE)|(noise_period::B8<<0)
	.byte	(12<<BITS_IN_NIBBLE)|(noise_period::B8<<0)
	.byte	(10<<BITS_IN_NIBBLE)|(noise_period::B8<<0)
	.byte	(8<<BITS_IN_NIBBLE)|(noise_period::E9<<0)
	.byte	(6<<BITS_IN_NIBBLE)|(noise_period::E9<<0)
	.byte	(8<<BITS_IN_NIBBLE)|(noise_period::E9<<0)
	.byte	(10<<BITS_IN_NIBBLE)|(noise_period::E9<<0)
	.byte	(8<<BITS_IN_NIBBLE)|(noise_period::E9<<0)
; ----------------
; kt_apu_sfx_noise_a - play noise A sfx
kt_apu_sfx_noise_a:
	sty	kt_apu_sfx_noise_current
	lda	#40
	sta	kt_apu_sfx_noise_len
; ----------------
; kt_apu_sfx_noise_a_ctd - continue noise A sfx
kt_apu_sfx_noise_a_ctd:
	lda	kt_apu_sfx_noise_len
	lsr	a
	tay
	lda	kt_apu_sfx_noise_a_data, y
	tax
	and	#noise_period::mask
	sta	NOISE_PERIOD
	txa
	lsr	a
	lsr	a
	lsr	a
	lsr	a
	ora	#channel_vol::constant_vol
	sta	NOISE_VOL
	lda	#8
	sta	NOISE_COUNTER
; ----------------
; kt_apu_sfx_noise_finish - common noise finish
kt_apu_sfx_noise_finish:
	dec	kt_apu_sfx_noise_len
	bne	:+ ; if (--len == 0) {
		lda	#channel_vol::constant_vol|channel_vol::silent
		sta	NOISE_VOL
		lda	#APU_NULL
		sta	kt_apu_sfx_noise_current
	: ; }

	rts
; ----------------------------------------------------------------------
; kt_apu_sfx_noise_play - play noise sound effects
	.export	kt_apu_sfx_noise_play
kt_apu_sfx_noise_play:
	ldy	kt_apu_sfx_noise_req
	beq	:+ ; if (req != APU_NULL) {
		lsr	kt_apu_sfx_noise_req
		bcs	kt_apu_sfx_noise_a
		lsr	kt_apu_sfx_noise_req
		bcs	kt_apu_sfx_noise_b
	: ; }

	lda	kt_apu_sfx_noise_current
	lsr	a
	bcs	kt_apu_sfx_noise_a_ctd
	lsr	a
	bcs	kt_apu_sfx_noise_finish
	rts
; ----------------------------------------------------------------------
; kt_apu_sfx_noise_b - play noise B sfx
kt_apu_sfx_noise_b:
	sty	kt_apu_sfx_noise_current
	lda	#32
	sta	kt_apu_sfx_noise_len

	lda	#channel_vol::envelope|9
	sta	NOISE_VOL
	lda	#noise_period::D10
	sta	NOISE_PERIOD
	lda	#8
	sta	NOISE_COUNTER
	lda	#channel_vol::envelope|15
	sta	TRIANGLE_VOL
	lda	#<((channel_counter::length_254<<8)|apu_chromatic_scale::A4+2)
	sta	TRIANGLE_TIMER
	lda	#>((channel_counter::length_254<<8)|apu_chromatic_scale::A4+2)
	sta	TRIANGLE_COUNTER
	jmp	kt_apu_sfx_noise_finish
