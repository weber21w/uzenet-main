.include	"sys/ppu.i"

.include	"const.i"

.include	"chr.i"

; ----------------------------------------------------------------------
; dlist_top_score_a - top score for player a
	.export	dlist_top_score_a
dlist_top_score_a:
.if	!.defined(KT)
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_3)
	.byte	(:++)-(:+)
	: .byte	chr_bg::top+1
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_11)
	.byte	(:++)-(:+)
	: .byte	chr_bg::top+2
	.byte	chr_bg::top+3
	.byte	chr_bg::top+4
	:
.else
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_2)
	.byte	(:++)-(:+)
	: .byte	chr_bg::top+1
	.byte	chr_bg::blanked_title+0
	.byte	chr_bg::blanked_title+1
	.byte	chr_bg::blanked_title+2
	.byte	chr_bg::blanked_title+3
	.byte	chr_bg::blanked_title+4
	:
.endif	; KT

	.byte	NMI_LIST_END
; ----------------------------------------------------------------------
; dlist_top_score_b - top score for player b
	.export	dlist_top_score_b
dlist_top_score_b:
.if	!.defined(KT)
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_21)
	.byte	(:++)-(:+)
	: .byte	chr_bg::top+0
	.byte	chr_bg::top+1
	:
.else
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_16)
	.byte	(:++)-(:+)
	: .byte	chr_bg::top+0
	.byte	chr_bg::top+1
	.byte	chr_bg::blanked_title+5
	.byte	chr_bg::blanked_title+6
	.byte	chr_bg::blanked_title+7
	.byte	chr_bg::blanked_title+8
	.byte	chr_bg::blanked_title+9
	:
.endif	; KT

	.byte	NMI_LIST_END
