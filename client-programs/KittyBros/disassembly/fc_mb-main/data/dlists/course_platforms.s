.include	"sys/ppu.i"

.include	"const.i"

; ----------------------------------------------------------------------
; dlisth_course_platforms - platform addresses and lengths
	.export	dlisth_course_platforms
dlisth_course_platforms:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_0)
	.byte	NMI_REPEAT|14

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_18)
	.byte	NMI_REPEAT|14

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_8)
	.byte	NMI_REPEAT|16

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_0)
	.byte	NMI_REPEAT|4

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_28)
	.byte	NMI_REPEAT|4

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_0)
	.byte	NMI_REPEAT|12

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_20)
	.byte	NMI_REPEAT|12

	.byte	BLOCK_LIST_A_END
; ----------------------------------------------------------------------
; dlisth_course_floor - floor addresses and lengths
	.export	dlisth_course_floor
	.export	dlisth_course_floor_end
dlisth_course_floor:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_27+PPU_BG_COL_0)
	.byte	NMI_REPEAT|32

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_28+PPU_BG_COL_0)
	.byte	NMI_REPEAT|32
dlisth_course_floor_end:
