.include	"sys/apu.i"

.include	"mem.i"

.include	"sound.i"

.if	.defined(OG_PAD)
.if	!.defined(V2)
	.if	!.defined(PAL)
		.res	43, $FF
	.else
		.res	7, $FF
	.endif	; PAL
.endif	; V2
.endif	; OG_PAD

; ----------------------------------------------------------------------
; apu_cycle - main APU engine entry
	.export	apu_cycle
apu_cycle:
	.if	!.defined(CLS)
		nop
		nop
		nop
		nop
		nop
		nop
		nop
	.endif	; !CLS

	lda	#SND_DMCFRAMECOUNT_DEFAULT
	sta	DMCFRAMECOUNT

	.if	.defined(CLS)
	lda	apu_music_base_req
	cmp	#music_base::empty
	bne	:+ ; if (base_req == empty) {
		jsr	apu_music_play

		lda	#APU_NULL
		sta	apu_music_base_req
	.endif	; CLS
	: ; }

	jsr	apu_sfx_pulse_1_play

	lda	#APU_NULL
	sta	apu_sfx_pulse_1_req
	sta	apu_sfx_pulse_2_req
	sta	apu_music_base_req

	sta	DMCDATA
	rts
