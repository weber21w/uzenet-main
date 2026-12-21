.include	"sys/apu.i"

.include	"mem.i"

.include	"sound.i"

; ----------------------------------------------------------------------
; apu_pulse_1_silence - quiet pulse 1
	.export	apu_pulse_1_silence
apu_pulse_1_silence:
	ldx	#channel_vol::duty_500|channel_vol::constant_vol|channel_vol::silent
	bne	apu_write_vol_pulse_1
; ----------------
; apu_write_sfx_pulse_1_raw - pulse 1 write from sound effects
	.export	apu_write_sfx_pulse_1_raw
apu_write_sfx_pulse_1_raw:
	ldy	#<~(pulse_sweep::enable)
; ----------------
; apu_write_base_pulse_1 - write basic pulse 1 properties
	.export	apu_write_base_pulse_1
apu_write_base_pulse_1:
	sty	PULSE1_SWEEP
apu_write_vol_pulse_1:
	stx	PULSE1_VOL
	rts
; ----------------------------------------------------------------------
; apu_write_sfx_pulse_1 - write sfx pulse 1 properties
	.export	apu_write_sfx_pulse_1
apu_write_sfx_pulse_1:
	stx	apu_sfx_pulse_1_len
	sty	apu_sfx_pulse_1_current
	bne	apu_write_note_pulse_1
; ----------------------------------------------------------------------
; apu_write_pulse_1 - write pulse 1 properties and note
	.export	apu_write_pulse_1
apu_write_pulse_1:
	jsr	apu_write_base_pulse_1
; ----------------
; apu_write_note_pulse_1 - write pulse 1 note
	.export	apu_write_note_pulse_1
apu_write_note_pulse_1:
	ldx	#CHANNEL_PULSE1*CHANNEL_SIZE
; ----------------
; apu_write_note - write note to APU
apu_write_note:
	tay
	lda	apu_notes+1, y
	beq	:+ ; if (apu_notes[y] != 0) {
		sta	CHANNEL_TIMER, x
		lda	apu_notes, y
		ora	#channel_counter::length_254
		sta	CHANNEL_COUNTER, x
	: ; }

	rts
; ----------------------------------------------------------------------
; apu_write_pulse_2 - write pulse 2 properties and note
	.export	apu_write_pulse_2
apu_write_pulse_2:
	jsr	apu_write_base_pulse_2
; ----------------
; apu_write_note_pulse_2 - write pulse 2 note
	.export	apu_write_note_pulse_2
apu_write_note_pulse_2:
	ldx	#CHANNEL_PULSE2*CHANNEL_SIZE
	bne	apu_write_note
; ----------------------------------------------------------------------
; apu_write_note_triangle - write triangle note
	.export	apu_write_note_triangle
apu_write_note_triangle:
	txa
	and	#SND_CMP_NOTE_MASK
	ldx	#CHANNEL_TRIANGLE*CHANNEL_SIZE
	bne	apu_write_note
; ----------------------------------------------------------------------
	.include	"../../data/apu/sweep_pipe_fighterfly.s"
	.include	"../../data/apu/notes.s"
	.include	"../../data/apu/lengths.s"
; ----------------------------------------------------------------------
; apu_write_sfx_pulse_2_raw - pulse 2 write from sound effects
	.export	apu_write_sfx_pulse_2_raw
apu_write_sfx_pulse_2_raw:
	ldy	#<~(pulse_sweep::enable)
; ----------------
; apu_write_base_pulse_2 - write basic pulse 2 properties
	.export	apu_write_base_pulse_2
apu_write_base_pulse_2:
	stx	PULSE2_VOL
	sty	PULSE2_SWEEP
	rts
