.include        "const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"actor.i"

; ----------------------------------------------------------------------
; cutscene_script_render - cycle the display list script
	.export	cutscene_script_render
cutscene_script_render:
	lda	cutscene_msg_timer
	bne	:+ ; if (timer == 0) {
		lda	cutscene_enemy
		asl	a
		tay
		lda	cutscene_enemy_harm_scripts, y
		sta	cutscene_data_ptr
		lda	cutscene_enemy_harm_scripts+1, y
		sta	cutscene_data_ptr+1
		lda	cutscene_msg_step
		asl	a
		tay
		inc	cutscene_msg_step
		lda	(cutscene_data_ptr), y
		sta	cutscene_msg_timer
		iny
		lda	(cutscene_data_ptr), y
		cmp	#cutscene_dlists::none
		beq	:++ ; if (*cutscene_data_ptr != none) {
			asl	a
			tay
			lda	cutscene_dlist_scripts, y
			sta	dlist_buffer_update_src
			lda	cutscene_dlist_scripts+1, y
			sta	dlist_buffer_update_src+1
			jsr	cutscene_dlist_buffer_update
		; }
	: ; }

	; if (cutscene_msg_timer > 0 || *cutscene_data_ptr != none) {
		dec	cutscene_msg_timer
	: ; }

	rts
; ----------------------------------------------------------------------
; cutscene_dlist_buffer_update - add data to the dynamic display list
cutscene_dlist_buffer_update:
	lda	#1
	sta	nmi_displist_req
	ldy	#0
	ldx	ppu_dlist_offset
	: ; for (entry of src) {
		lda	(dlist_buffer_update_src), y
		sta	ppu_dlist_data, x
		beq	:++ ; if (*data != NMI_LIST_END) {
			iny
			inx
			lda	(dlist_buffer_update_src), y
			sta	ppu_dlist_data, x
			iny
			inx
			lda	(dlist_buffer_update_src), y
			sta	ppu_dlist_data, x
			iny
			inx
			sta	cutscene_dlist_count
			: ; for (entry of dlist_buffer) {
				lda	(dlist_buffer_update_src), y
				sta	ppu_dlist_data, x

				iny
				inx
				dec	cutscene_dlist_count
				bne	:-
			; }

			jmp	:--
		; }
	: ; }

	stx	ppu_dlist_offset
	rts