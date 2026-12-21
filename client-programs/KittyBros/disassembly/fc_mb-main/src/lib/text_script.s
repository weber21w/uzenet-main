.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"charmap.slot.i"
.include	"chr_ext.i"

.linecont	+

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
	.export	lib_text_req
	.export	lib_text_ptr
	.export	lib_text_script_data_b
	.export	lib_text_script_data_a_1
	.export	lib_text_script_data_a_3
	.export	lib_text_script_data_a_2
lib_text_req:	.byte	0
lib_text_ptr:	.dbyt	0
lib_text_script_data_b:		.byte	0
lib_text_script_data_a_1:	.byte	0
lib_text_script_data_a_3:	.byte	0
lib_text_script_data_a_2:	.byte	0
; ----------------
; lib_text_script - render script tiles
	.export	lib_text_script
lib_text_script:
	lda	lib_text_req
	beq	:+++++ ; if (req) {
		lda	lib_text_script_data_a_id
		beq	:++++ ; if (data_a.id > 0) {
			lda	lib_text_ptr+1

			pha
			sec
			sbc	#<PPU_VRAM_COLUMN_COUNT
			sta	lib_text_ptr+1
			lda	lib_text_ptr

			pha
			sbc	#>PPU_VRAM_COLUMN_COUNT
			sta	lib_text_ptr
			lda	lib_text_script_data_b

			pha
			lda	lib_text_script_data_a_id
			cmp	#1
			bne	:+ ; if (data_a.id == 1) {
				lda	lib_text_script_data_a_1
			jmp	:+++
			: cmp	#2
			bne	:+ ; } else if (data_a.id == 2) {
				lda	lib_text_script_data_a_2
			jmp	:++
			: ; } else {
				lda	lib_text_script_data_a_3
			: ; }
			sta	lib_text_script_data_b
			jsr	lib_text_script_write_text
			pla

			sta	lib_text_script_data_b
			pla

			sta	lib_text_ptr
			pla

			sta	lib_text_ptr+1
		: ; }

        ; lib_text_script_write_text - write text
	lib_text_script_write_text:
		lda	lib_text_ptr
		sta	PPU_VRAM_AR
		lda	lib_text_ptr+1
		sta	PPU_VRAM_AR
		lda	lib_text_script_data_b
		sta	PPU_VRAM_IO

		lda	#0
		sta	lib_text_req
		lda	#0
		sta	lib_text_script_data_a_id
	: ; }

	rts
