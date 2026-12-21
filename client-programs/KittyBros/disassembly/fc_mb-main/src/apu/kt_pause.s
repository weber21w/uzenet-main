.include	"sys/apu.i"

.include	"mem.i"
.include	"sound.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
kt_apu_pause_debounce_steps:
	.byte	8
	.byte	12
	.byte	16
	.byte	20
kt_apu_pause_debounce_steps_end:
kt_apu_pause_note_steps:
	.byte	kt_sound_notes::A5
	.byte	kt_sound_notes::E5
	.byte	kt_sound_notes::D5
	.byte	kt_sound_notes::Cx5
kt_apu_pause_note_steps_end:
	.assert	((kt_apu_pause_note_steps_end-kt_apu_pause_note_steps)=(kt_apu_pause_debounce_steps_end-kt_apu_pause_debounce_steps))\
	,error\
	,"kt_apu_pause_note_steps mis-sized"
; ----------------------------------------------------------------------
; kt_apu_pause_toggle - initiate a toggle of pause
	.export	kt_apu_pause_toggle
kt_apu_pause_toggle:
	ldx	#dmcstatus::pulse_1
	stx	kt_apu_pause_toggling
	stx	DMCSTATUS

	lda	#20
	sta	kt_apu_pause_debounce
	lda	#<((kt_apu_pause_debounce_steps_end-kt_apu_pause_debounce_steps)-1)
	sta	kt_apu_pause_debounce_step

	ldx	#channel_vol::duty_500|channel_vol::constant_vol|15
	ldy	#<~pulse_sweep::enable
	jsr	kt_apu_write_base_pulse_1
	rts
; ----------------------------------------------------------------------
; kt_apu_pause_toggle_done - burndown on pause sound
	.export	kt_apu_pause_toggle_done
kt_apu_pause_toggle_done:
	ldy	kt_apu_pause_debounce_step
	lda	kt_apu_pause_debounce
	cmp	kt_apu_pause_debounce_steps, y
	bne	:+ ; if (debounce == step) {
		lda	kt_apu_pause_note_steps, y
		jsr	kt_apu_write_note_pulse_1
		dec	kt_apu_pause_debounce_step
	: ; }

	dec	kt_apu_pause_debounce
	bne	:+ ; if (--debounce == 0) {
		lda	#channel_vol::duty_125|channel_vol::constant_vol|channel_vol::silent
		sta	PULSE1_VOL

		lda	#0
		sta	kt_apu_pause_toggling
	: ; }

	rts
