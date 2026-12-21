.include	"sys/ppu.i"

.include	"mem.i"
.include	"actor.i"

; ----------------------------------------------------------------------
; cutscene_disable_coin_b - disable coin_b actors in cutscene mode
	.export	cutscene_disable_coin_b
cutscene_disable_coin_b:
	lda	actor_misc_a+actor_fields::id
	cmp	#actor_ids::coin_b
	bne	:+ ; if (actor.id == coin_b) {
		lda	#0
		sta	actor_misc_a+actor_fields::active
	: ; }

	rts
; ----------------------------------------------------------------------
; cutscene_slipice_mask - apply priority mask to slipice
	.export	cutscene_slipice_mask
cutscene_slipice_mask:
	lda	cutscene_enemy
	cmp	#actor_enemies::ext_slipice
	bne	:+++ ; if (enemy == slipice) {
		lda	#19

		ldx	#0
		ldy	#40
		: ; for () {
			inx
			inx

			lda	oam_buffer+(OBJ_SIZE*16)+OBJ_ATTR-2, x
			cmp	#obj_attr::priority_high|obj_attr::color3
			bne	:+ ; if (obj.priority == high) {
				lda	#obj_attr::priority_low|obj_attr::color3
				sta	oam_buffer+(OBJ_SIZE*16)+OBJ_ATTR-2, x
			: ; }

			inx
			inx
			dey
			bne	:--
		; }
	: ; }

	rts
