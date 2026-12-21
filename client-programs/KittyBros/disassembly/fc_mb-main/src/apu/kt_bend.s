.include	"sys/apu.i"

.include	"mem.i"
.include	"sound.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; kt_apu_write_bend_pulse_1 - write pulse 1 bend
	.export	kt_apu_write_bend_pulse_1
kt_apu_write_bend_pulse_1:
	lda	kt_apu_sfx_pulse_1_len
	bne	:+ ; if (sfx_len == 0) {
		lda	kt_apu_pulse_1_note_len
	: ; }
	ldx	#CHANNEL_PULSE1*CHANNEL_SIZE
	ldy	kt_apu_note_pulse_1

	bne	kt_apu_write_bend
; ----------------
; kt_apu_write_bend_pulse_2 - write pulse 2 bend
	.export	kt_apu_write_bend_pulse_2
kt_apu_write_bend_pulse_2:
	lda	kt_apu_pulse_2_note_len
	ldx	#CHANNEL_PULSE2*CHANNEL_SIZE
	ldy	kt_apu_note_pulse_2
; ----------------
; kt_apu_write_bend - write the bend
kt_apu_write_bend:
	sty	kt_apu_bend_note
	lsr	a
	lsr	a
	lsr	a
	bcs	:+ ; if (neg) {
		lda	#<-2
		clc
		adc	kt_apu_bend_note
	bne	:++
	: ; } else {
		lda	#2
		clc
		adc	kt_apu_bend_note
	: ; }
	sta	CHANNEL_TIMER, x
	rts
