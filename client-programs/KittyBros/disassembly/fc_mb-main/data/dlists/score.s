.include	"sys/ppu.i"

.if	!.defined(KT)
DISP_SCORE_COL_A	= PPU_BG_COL_14
DISP_SCORE_COL_B	= PPU_BG_COL_4
DISP_SCORE_COL_C	= PPU_BG_COL_23
.else
DISP_SCORE_COL_A	= PPU_BG_COL_0
DISP_SCORE_COL_B	= PPU_BG_COL_9
DISP_SCORE_COL_C	= PPU_BG_COL_24
.endif	; KT

; ----------------------------------------------------------------------
; disp_scores - score addresses for display lists
	.export	disp_scores
disp_scores:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_3+DISP_SCORE_COL_A)
	.byte	6, 0

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_3+DISP_SCORE_COL_B)
	.byte	6, 0

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_3+DISP_SCORE_COL_C)
	.byte	6, 0
