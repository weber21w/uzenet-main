.include	"sys/ppu.i"

.include	"mem.i"
.include	"mem_low.i"

; ----------------------------------------------------------------------
; cutscene_actor_init - prepare actor animations for cutscene mode
	.export	cutscene_actor_init
cutscene_actor_init:
	lda	cutscene_enemy
	asl	a
	asl	a
	tay
	iny
	lda	cutscene_actor_ani_base_tbl, y
	sta	cutscene_actor_ani_frame
	lda	cutscene_enemy
	asl	a
	asl	a
	tay
	iny
	lda	cutscene_actor_ani_agro_tbl, y
	sta	cutscene_actor_ani_frame+1
	lda	#1
	sta	cutscene_actor_ani_timer
	sta	cutscene_actor_ani_timer+1
	rts
; ----------------------------------------------------------------------
; cutscene_actor_render - perform the frame increment for actors
	.export	cutscene_actor_render
cutscene_actor_render:
	lda	cutscene_enemy
	asl	a
	asl	a
	tay
	lda	cutscene_actor_ani_base_tbl, y
	sta	cutscene_ani_script_timer
	iny
	lda	cutscene_actor_ani_base_tbl, y
	sta	cutscene_ani_script_frame_start
	iny
	lda	cutscene_actor_ani_base_tbl, y
	sta	cutscene_ani_script_frame_end
	iny
	lda	cutscene_actor_ani_base_tbl, y
	sta	cutscene_ani_script_oam_idx
	ldx	#0
	jsr	cutscene_actor_render_do
; ----------------
	lda	cutscene_enemy
	asl	a
	asl	a
	tay
	lda	cutscene_actor_ani_agro_tbl, y
	sta	cutscene_ani_script_timer
	iny
	lda	cutscene_actor_ani_agro_tbl, y
	sta	cutscene_ani_script_frame_start
	iny
	lda	cutscene_actor_ani_agro_tbl, y
	sta	cutscene_ani_script_frame_end
	iny
	lda	cutscene_actor_ani_agro_tbl, y
	sta	cutscene_ani_script_oam_idx
	ldx	#1
; ----------------
; cutscene_actor_render_do - perform the frame increment for an actor
cutscene_actor_render_do:
	dec	cutscene_actor_ani_timer, x
	bne	:+ ; if (--timer == 0) {
		lda	cutscene_ani_script_timer
		sta	cutscene_actor_ani_timer, x

		inc	cutscene_actor_ani_frame, x
		lda	cutscene_actor_ani_frame, x
		cmp	cutscene_ani_script_frame_end
		bne	:+ ; if (++frame == frame_end) {
			lda	cutscene_ani_script_frame_start
			sta	cutscene_actor_ani_frame, x
		; }
	: ; }
	
	lda	cutscene_actor_ani_frame, x
	asl	a
	tay
	lda	cutscene_oam_tbl, y
	sta	oam_buffer_copy_src
	lda	cutscene_oam_tbl+1, y
	sta	oam_buffer_copy_src+1
	ldx	cutscene_ani_script_oam_idx
	jsr	cutscene_oam_buffer_copy
	rts
; ----------------------------------------------------------------------
; cutscene_oam_buffer_copy - copy cutscene sprite data into OAM in a loop
cutscene_oam_buffer_copy:
	ldy	#0
	: ; for (entry of oam_buffer_copy_src) {
		lda	(oam_buffer_copy_src), y
		sta	oam_buffer, x
		inx
		iny
		cpy	#(OBJ_SIZE*4)
		bne	:-
	; }

	rts
