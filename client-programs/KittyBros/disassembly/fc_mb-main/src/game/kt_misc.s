.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"charmap.slot.i"
.include	"chr_ext.i"

.linecont	+

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
	.export	lib_text_script_ptr
	.export	lib_text_script_data_a_id
	.export	lib_text_script_req
lib_text_script_ptr:		.addr	0
lib_text_script_data_a_id:	.byte	0
lib_text_script_req:		.byte	0
lib_text_script_idx:		.byte	0
; ----------------
; lib_text_script_proc - process text with special characters
	.export	lib_text_script_proc
lib_text_script_proc:
	lda	lib_text_script_req
	beq	:++++++ ; if (lib_text_script_req > 0) {
		cmp	#2
		beq	:+ ; if (lib_text_script_req == 1) {
			ldy	#0
			lda	lib_text_script_ptr
			sta	lib_text_script_buffer
			lda	lib_text_script_ptr+1
			sta	lib_text_script_buffer+1
			lda	(lib_text_script_buffer), y
			sta	lib_text_ptr
			iny
			lda	(lib_text_script_buffer), y
			sta	lib_text_ptr+1
			iny
			sty	lib_text_script_idx

			inc	lib_text_script_req
		: ; }
		
		ldy	lib_text_script_idx
		lda	lib_text_script_ptr
		sta	lib_text_script_buffer
		lda	lib_text_script_ptr+1
		sta	lib_text_script_buffer+1
		lda	(lib_text_script_buffer), y
		iny
		cmp	#LIB_TEXT_BUFFER_END
		beq	:++++++ ; if (*buffer != end) {
			cmp	#LIB_TEXT_SUB_A
			bne	:+ ; if (*buffer.in(a, b, c)) {
				; if (*buffer == a) {
					lda	#1
					sta	lib_text_script_data_a_id
				jmp	:+++
				: cmp	#LIB_TEXT_SUB_B
				bne	:+ ; } else if (*buffer == b) {
					lda	#2
					sta	lib_text_script_data_a_id
				jmp	:++
				: cmp	#LIB_TEXT_SUB_C
				bne	:++ ; } else {
					lda	#3
					sta	lib_text_script_data_a_id
				: ; }

				lda	(lib_text_script_buffer), y
				iny
			: ; }
			sta	lib_text_script_data_b

			lda	#1
			sta	lib_text_req
			tya
			tay
			lda	lib_text_ptr+1
			clc
			adc	#<1
			sta	lib_text_ptr+1
			lda	lib_text_ptr
			adc	#>1
			sta	lib_text_ptr
			sty	lib_text_script_idx
			: rts
		: ; } else {
			dec	lib_text_script_req
			dec	lib_text_script_req
			rts
		; }
	; }
; ----------------------------------------------------------------------
	.export	lib_text_commit_req_count
	.export	lib_text_commit_ptr
lib_text_commit_req_count:	.byte	0
lib_text_commit_ptr:	.dbyt	0
; ----------------
	.export	lib_text_commit
lib_text_commit:
	lda	lib_text_commit_req_count
	beq	:++++++++ ; if (req_count > 0) {
		ldy	PPU_SR

		ldy	#3
		cmp	#3
		bne	:+
		jmp	:++
		: cmp	#2
		bne	:+++
		: ; if (req_count.in(3, 2)) {
			; for (y = 3; y > 0; y--) {
				lda	lib_text_commit_ptr
				sta	PPU_VRAM_AR
				lda	lib_text_commit_ptr+1
				sta	PPU_VRAM_AR
				clc
				adc	#<PPU_VRAM_COLUMN_COUNT
				sta	lib_text_commit_ptr+1
				lda	lib_text_commit_ptr
				adc	#>PPU_VRAM_COLUMN_COUNT
				sta	lib_text_commit_ptr

				ldx	#22
				lda	#chr_slot_bg::blank_01
				: ; for (x = 22; x > 0; x--) {
					sta	PPU_VRAM_IO
					dex
					bne	:-
				; }

				dey
				bne	:--
			; }
			jmp	:++++
		: ; } else {
			lda	lib_text_script_ptr
			sta	lib_text_script_buffer
			lda	lib_text_script_ptr+1
			sta	lib_text_script_buffer+1
			ldy	#0
			: ; for (y = 0; buffer[y] != 0xFF; y++) {
				lda	(lib_text_script_buffer), y
				cmp	#LIB_TEXT_BUFFER_END
				beq	:++ ; if (buffer[y] != 0xFF) {
					sta	PPU_VRAM_AR
					iny
					lda	(lib_text_script_buffer), y
					iny
					sta	PPU_VRAM_AR
					lda	(lib_text_script_buffer), y
					tax
					iny
					: ; for (x; x > 0; x--) {
						lda	(lib_text_script_buffer), y
						sta	PPU_VRAM_IO

						iny
						dex
						bne	:-
					; }
					jmp	:--
				; } else break;
			; }
		: ; }

		dec	lib_text_commit_req_count
	: ; }

	rts
; ----------------------------------------------------------------------
; kt_name_disp_load - load in the dynamic name CHR
	.export	kt_name_disp_load
kt_name_disp_load:
	lda	PPU_SR

	lda	#>(PPU_VRAM_CHR1+(104*PPU_CHR_SIZE))
	sta	PPU_VRAM_AR
	lda	#<(PPU_VRAM_CHR1+(104*PPU_CHR_SIZE))
	sta	PPU_VRAM_AR
	ldy	#0
	: ; for () {
		ldx	#PPU_CHR_SIZE/2
		: ; for () {
			lda	kt_name_chr, y
			sta	PPU_VRAM_IO
			iny
			dex
			bne	:-
		; }

		txa
		ldx	#PPU_CHR_SIZE/2
		: ; for () {
			sta	PPU_VRAM_IO
			dex
			bne	:-
		; }

		cpy	#(10*(PPU_CHR_SIZE/2))
		bne	:---
	; }

	rts
