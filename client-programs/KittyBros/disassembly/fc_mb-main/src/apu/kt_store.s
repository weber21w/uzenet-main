.include	"sys/apu.i"
.include	"sys/fds.i"

.include	"mem.i"
.include	"sound.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; kt_apu_write_note_ext - write external channel note
	.export	kt_apu_write_note_ext
kt_apu_write_note_ext:
	ldx	#CHANNEL_EXT*CHANNEL_SIZE
	bne	kt_apu_write_note_check
; ----------------------------------------------------------------------
; kt_apu_write_base_pulse_1 - write basic pulse 1 properties
	.export	kt_apu_write_base_pulse_1
kt_apu_write_base_pulse_1:
	stx	PULSE1_VOL
	sty	PULSE1_SWEEP
	rts
; ----------------
; kt_apu_write_base_pulse_2 - write basic pulse 2 properties
kt_apu_write_base_pulse_2:
	stx	PULSE2_VOL
	sty	PULSE2_SWEEP
	rts
; ----------------------------------------------------------------------
; kt_apu_write_pulse_2 - write pulse 2 properties and note
kt_apu_write_pulse_2:
	jsr	kt_apu_write_base_pulse_2
; ----------------
; kt_apu_write_note_pulse_2 - write pulse 2 note
	.export	kt_apu_write_note_pulse_2
kt_apu_write_note_pulse_2:
	ldx	#CHANNEL_PULSE2*CHANNEL_SIZE
	bne	kt_apu_write_note_check
; ----------------
; kt_apu_write_note_triangle - write triangle note
	.export	kt_apu_write_note_triangle
kt_apu_write_note_triangle:
	ldx	#CHANNEL_TRIANGLE*CHANNEL_SIZE
	bne	kt_apu_write_note_check
; ----------------
; kt_apu_write_pulse_1 - write pulse 1 properties and note
	.export	kt_apu_write_pulse_1
kt_apu_write_pulse_1:
	jsr	kt_apu_write_base_pulse_1
; ----------------
; kt_apu_write_note_pulse_1 - write pulse 1 note
        .export kt_apu_write_note_pulse_1
kt_apu_write_note_pulse_1:
	ldx	#CHANNEL_PULSE1*CHANNEL_SIZE
kt_apu_write_note_check:
	cmp	#KT_SND_NOTE_NULL
	bne	kt_apu_write_note
	lda	#0
	rts
; ----------------
; kt_apu_write_note - write note to APU
kt_apu_write_note:
	ldy	#0
	sty	kt_apu_octave
	sec
	: ; for () {
		tay
		inc	kt_apu_octave
		sbc	#(APU_OCTAVE_SIZE*WORD_SIZE)
		beq	:+
		bcs	:-
	: ; }

	cpx	#CHANNEL_EXT*CHANNEL_SIZE
	bne	:++ ; if (channel == ext_fds) {
		lda	kt_apu_notes_wave-2, y
		sta	kt_apu_note
		lda	kt_apu_notes_wave-1, y
		sta	kt_apu_note+1
		: ; for (bit of note) {
			asl	kt_apu_note
			rol	kt_apu_note+1

			dec	kt_apu_octave
			bne	:-
		; }

		lda	kt_apu_note
		sta	FDS_SND_FREQ
		lda	#FDS_SND_MOD_ENV_4X
		sta	FDS_SND_FREQ+1
		lda	kt_apu_note+1
		sta	FDS_SND_FREQ+1
		rts
	: ; } else {
		lda	kt_apu_notes-2, y
		sta	kt_apu_note
		lda	kt_apu_notes-1, y
		sta	kt_apu_note+1
		: ; for (bit of note) {
			lsr	kt_apu_note+1
			ror	kt_apu_note

			dec	kt_apu_octave
			bne	:-
		; }

		lda	kt_apu_note
		sta	CHANNEL_TIMER, x
		cpx	#CHANNEL_PULSE1*CHANNEL_SIZE
		bne	:+ ; if (channel == pulse_1) {
			sta	kt_apu_note_pulse_1
		bne	:++
		: cpx	#CHANNEL_PULSE2*CHANNEL_SIZE
		bne	:+ ; } else if (channel == pulse_2) {
			sta	kt_apu_note_pulse_2
		: ; }

		lda	kt_apu_note+1
		ora	#channel_counter::length_254
		sta	CHANNEL_COUNTER, x
		rts
	; }
