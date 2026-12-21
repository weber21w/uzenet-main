.include	"mem.i"
.include	"mem_low.i"
.include	"charmap.i"

; ----------------------------------------------------------------------
; nt_init_bg3 - blank BG3
	.export	nt_init_bg3
nt_init_bg3:
	lda	#3
	jsr	nt_init_blank
; ----------------
; nt_init_bg1 - blank BG1
	.export	nt_init_bg1
nt_init_bg1:
	lda	#1
; ----------------
; nt_init_blank - blank a BG nametable
nt_init_blank:
	sta	nt_init_nt_id
	lda	#' '
	sta	nt_init_clear_chr

.if	!.defined(V2)
	jmp	nt_init
.endif	; KT
