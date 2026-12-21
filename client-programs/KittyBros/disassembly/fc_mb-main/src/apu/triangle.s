.include	"sys/apu.i"

.include	"mem.i"

.include	"sound.i"

; ----------------------------------------------------------------------
; apu_music_triangle - triangle music track
	.export	apu_music_triangle
apu_music_triangle:
	ldy	apu_triangle_offset
	beq	:+++
	dec	apu_triangle_note_len
	bne	:+++ ; if (this.offset > 0 && --this.note_len == 0) {
		inc	apu_triangle_offset
		lda	(apu_track), y
		jsr	apu_note_decomp
		sta	apu_triangle_note_len
		clc
		adc	#<-2
		asl	a
		asl	a
		cmp	#SND_TRIANGLE_VOL_MAX
		bcc	:+ ; if (((this.note_len - 2) * 4) >= VOL_MAX) {
			lda	#SND_TRIANGLE_VOL_MAX
		: ; }
		ldy	snd_header_offset
		bne	:+ ; if (this.header_offset == 0) {
			lda	#triangle_vol::counter_halt|triangle_vol::full
		: ; }
		sta	TRIANGLE_VOL
		jsr	apu_write_note_triangle
	: ; }
