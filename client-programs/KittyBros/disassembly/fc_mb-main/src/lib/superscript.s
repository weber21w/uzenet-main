.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"charmap.slot.i"
.include	"chr_ext.i"

.linecont	+

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; lib_text_superscript_2_stage - lib_text_superscript_2 operating stage
	.export	lib_text_superscript_2_stage
lib_text_superscript_2_stage:	.byte	0
; ----------------
; lib_text_superscript_2 - place superscript 2
	.export	lib_text_superscript_2
lib_text_superscript_2:
	lda	lib_text_superscript_2_stage
	bne	:+
	jmp	:+++++++++
	: cmp	#3
	bne	:+++ ; if (stage == 3) {
		dec	lib_text_superscript_2_stage

		ldy	#0
		lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_8)
		sta	PPU_VRAM_AR
		lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_8)
		sta	PPU_VRAM_AR
		lda	PPU_VRAM_IO
		: ; for (entry of row_a.data) {
			lda	PPU_VRAM_IO
			sta	lib_superscript_dlist_row_a_data, y

			iny
			cpy	#<(lib_superscript_dlist_row_a_data_end-lib_superscript_dlist_row_a_data)
			bne	:-
		; }

		ldy	#0
		lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_8)
		sta	PPU_VRAM_AR
		lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_8)
		sta	PPU_VRAM_AR
		lda	PPU_VRAM_IO
		: ; for (entry of row_b.data) {
			lda	PPU_VRAM_IO
			sta	lib_superscript_dlist_row_b_data, y

			iny
			cpy	#<(lib_superscript_dlist_row_b_data_end-lib_superscript_dlist_row_b_data)
			bne	:-
		; }
	jmp	:++++++
	: lda	lib_text_superscript_2_stage
	cmp	#2
	bne	:+++ ; } else if (stage == 2) {
		dec	lib_text_superscript_2_stage

		lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_8)
		sta	PPU_VRAM_AR
		lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_8)
		sta	PPU_VRAM_AR
		ldy	#0
		: ; for (entry of row_a.data) {
			lda	lib_superscript_dlist_row_a_data, y
			sta	PPU_VRAM_IO

			iny
			cpy	#<(lib_superscript_dlist_row_a_data_end-lib_superscript_dlist_row_a_data)
			bne	:-
		; }

		lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_8)
		sta	PPU_VRAM_AR
		lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_8)
		sta	PPU_VRAM_AR
		ldy	#0
		: ; for (entry of row_b.data) {
			lda	lib_superscript_dlist_row_b_data, y
			sta	PPU_VRAM_IO

			iny
			cpy	#<(lib_superscript_dlist_row_b_data_end-lib_superscript_dlist_row_b_data)
			bne	:-
		; }
	jmp	:+++
	: ; } else if (stage > 0) {
		dec	lib_text_superscript_2_stage

		lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_8)
		sta	PPU_VRAM_AR
		lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_8)
		sta	PPU_VRAM_AR
		jsr	kt_slot_rollup_clear

		lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_8)
		sta	PPU_VRAM_AR
		lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_8)
		sta	PPU_VRAM_AR

	kt_slot_rollup_clear:
		ldy	#0
		lda	#' '
		: ; for (entry of PPU_VRAM_IO) {
			sta	PPU_VRAM_IO

			iny
			cpy	#<(lib_superscript_dlist_row_a_data_end-lib_superscript_dlist_row_a_data)
			bne	:-
		; }
	: ; }

	rts
; ----------------------------------------------------------------------
lib_superscript_dlist_row_a:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_8
	.byte	lib_superscript_dlist_row_a_data_end-lib_superscript_dlist_row_a_data
lib_superscript_dlist_row_a_data:
	.res	16, 0
lib_superscript_dlist_row_a_data_end:
	.byte	0, 0

lib_superscript_dlist_row_b:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_8
	.byte	lib_superscript_dlist_row_b_data_end-lib_superscript_dlist_row_b_data
lib_superscript_dlist_row_b_data:
	.res	16, 0
lib_superscript_dlist_row_b_data_end:
	.byte	0, 0

	.byte	NMI_LIST_END_FDS
; ----------------
	.assert	((lib_superscript_dlist_row_b_data_end-lib_superscript_dlist_row_b_data)=(lib_superscript_dlist_row_a_data_end-lib_superscript_dlist_row_a_data))\
	,error\
	,"kt_slot_dlist_row_b_data mis-sized"
; ----------------
lib_superscript_dlist_unk:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_8
	.byte	NMI_REPEAT|16, chr_slot_bg::blank_03
; ----------------------------------------------------------------------
; lib_text_superscript_3 - place superscript 3
	.export	lib_text_superscript_3
lib_text_superscript_3:
	lda	lib_text_superscript_3_stage
	beq	:++++
	dec	lib_text_superscript_3_stage
	beq	:+++ ; if (stage == 1) {
		ldy	#0
		lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_8)
		sta	PPU_VRAM_AR
		lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_8)
		sta	PPU_VRAM_AR
		lda	PPU_VRAM_IO
		: ; for (entry of row_a.data) {
			lda	PPU_VRAM_IO
			sta	lib_superscript_dlist_row_a_data, y

			iny
			cpy	#<(lib_superscript_dlist_row_a_data_end-lib_superscript_dlist_row_a_data)
			bne	:-
		; }

		ldy	#0
		lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_8)
		sta	PPU_VRAM_AR
		lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_8)
		sta	PPU_VRAM_AR
		lda	PPU_VRAM_IO
		: ; for (entry of row_b.data) {
			lda	PPU_VRAM_IO
			sta	lib_superscript_dlist_row_b_data, y

			iny
			cpy	#<(lib_superscript_dlist_row_b_data_end-lib_superscript_dlist_row_b_data)
			bne	:-
		; }
	jmp	:++
	: ; } else if (stage > 1) {
		jsr	lib_text_superscript_3_write
	: ; }

	rts
; ----------------
; lib_text_superscript_3_write - write back for 3 row rollup
lib_text_superscript_3_write:
	lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_8)
	sta	PPU_VRAM_AR
	lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_8)
	sta	PPU_VRAM_AR
	ldy	#0
	: ; for (entry of row_a.data) {
		lda	lib_superscript_dlist_row_a_data, y
		sta	PPU_VRAM_IO

		iny
		cpy	#<(lib_superscript_dlist_row_a_data_end-lib_superscript_dlist_row_a_data)
		bne	:-
	; }

	lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_8)
	sta	PPU_VRAM_AR
	lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_8)
	sta	PPU_VRAM_AR
	ldy	#0
	: ; for (entry of row_b.data) {
		lda	lib_superscript_dlist_row_b_data, y
		sta	PPU_VRAM_IO
		iny
		cpy	#<(lib_superscript_dlist_row_b_data_end-lib_superscript_dlist_row_b_data)
		bne	:-
	; }

	lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_8)
	sta	PPU_VRAM_AR
	lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_8)
	sta	PPU_VRAM_AR
	ldy	#0
	lda	#' '
	: ; for (entry of PPU_VRAM_IO)
		sta	PPU_VRAM_IO
		iny
		cpy	#<(lib_superscript_dlist_row_a_data_end-lib_superscript_dlist_row_a_data)
		bne	:-
	; }

	rts
