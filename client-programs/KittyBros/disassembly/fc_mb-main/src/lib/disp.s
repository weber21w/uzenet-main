.include	"sys/ppu.i"

.include	"mem.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; lib_disp_ppu_off - turn off the display entirely
	.export	lib_disp_ppu_off
lib_disp_ppu_off:
	jsr	lib_disp_blk_on
	jmp	lib_disp_vblk_off
; ----------------------------------------------------------------------
; lib_disp_ppu_on - turn on the display
	.export	lib_disp_ppu_on
lib_disp_ppu_on:
	jsr	lib_disp_vblk_on
	jmp	lib_disp_blk_off
; ----------------
; lib_disp_blk_off - turn off blanking
	.export	lib_disp_blk_off
lib_disp_blk_off:
	lda	ppu_ctlr1_b
	ora	#(ppu_ctlr1::objblk_off|ppu_ctlr1::bgblk_off)
	bne	lib_disp_blk_set
; ----------------
; lib_disp_objblk_on - turn on object blanking
	.export	lib_disp_objblk_on
lib_disp_objblk_on:
	lda	ppu_ctlr1_b
	and	#<~ppu_ctlr1::objblk_bit
	bne	lib_disp_blk_set
; ----------------
; lib_disp_blk_on - turn on blanking
	.export	lib_disp_blk_on
lib_disp_blk_on:
	lda	ppu_ctlr1_b
	and	#<~(ppu_ctlr1::objblk_bit|ppu_ctlr1::bgblk_bit)
; ----------------
lib_disp_blk_set:
	sta	ppu_ctlr1_b
; ----------------
; lib_core_loop - loop over RNG until NMI
	.export	lib_core_loop, lib_core_loop_rts
lib_core_loop:
	lda	#0
	sta	lib_core_nmi_done
	: ; while (!kt_nmi_done) {
		jsr	lib_rand_b

		lda	lib_core_nmi_done
		beq	:-
	; }

lib_core_loop_rts:
	rts
; ----------------------------------------------------------------------
; lib_disp_vblk_on - enable vertical interrupt
	.export	lib_disp_vblk_on
lib_disp_vblk_on:
	lda	ppu_ctlr0_b
	ora	#ppu_ctlr0::int
	bne	lib_disp_vblk_set
; ----------------
; lib_disp_vblk_off - disable vertical interrupt
	.export	lib_disp_vblk_off
lib_disp_vblk_off:
	lda	ppu_ctlr0_b
	and	#<~ppu_ctlr0::int
; ----------------
lib_disp_vblk_set:
	sta	ppu_ctlr0_b
	sta	PPU_CTLR0
	rts
