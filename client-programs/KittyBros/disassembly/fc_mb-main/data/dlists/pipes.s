.include	"sys/ppu.i"

.include	"const.i"

.include	"chr.i"

; ----------------------------------------------------------------------
; dlist_pipes - course pipes
	.export	dlist_pipes
dlist_pipes:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_2)
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+25
	.byte	chr_bg::pipes+24
	.byte	chr_bg::pipes+3
	.byte	chr_bg::pipes+23
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_0)
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+8
	.byte	chr_bg::pipes+30
	.byte	chr_bg::pipes+29
	.byte	chr_bg::pipes+28
	.byte	chr_bg::pipes+14
	.byte	chr_bg::pipes+27
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_0)
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+13
	.byte	chr_bg::pipes+35
	.byte	chr_bg::pipes+34
	.byte	chr_bg::pipes+33
	.byte	chr_bg::pipes+19
	.byte	chr_bg::pipes+32
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_0)
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+16
	.byte	chr_bg::pipes+40
	.byte	chr_bg::pipes+16
	.byte	chr_bg::pipes+38
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_26)
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+0
	.byte	chr_bg::pipes+3
	.byte	chr_bg::pipes+1
	.byte	chr_bg::pipes+2
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_26)
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+4
	.byte	chr_bg::pipes+14
	.byte	chr_bg::pipes+5
	.byte	chr_bg::pipes+6
	.byte	chr_bg::pipes+7
	.byte	chr_bg::pipes+8
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_26)
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+9
	.byte	chr_bg::pipes+19
	.byte	chr_bg::pipes+10
	.byte	chr_bg::pipes+11
	.byte	chr_bg::pipes+12
	.byte	chr_bg::pipes+13
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_28)
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+15
	.byte	chr_bg::pipes+16
	.byte	chr_bg::pipes+17
	.byte	chr_bg::pipes+18
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_0)
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+8
	.byte	chr_bg::pipes+8
	.byte	chr_bg::pipes+8
	.byte	chr_bg::pipes+30
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_0)
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+13
	.byte	chr_bg::pipes+13
	.byte	chr_bg::pipes+13
	.byte	chr_bg::pipes+35
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_0)
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+18
	.byte	chr_bg::pipes+18
	.byte	chr_bg::pipes+18
	.byte	chr_bg::pipes+40
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_28)
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+7
	.byte	chr_bg::pipes+8
	.byte	chr_bg::pipes+8
	.byte	chr_bg::pipes+8
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_28)
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+12
	.byte	chr_bg::pipes+13
	.byte	chr_bg::pipes+13
	.byte	chr_bg::pipes+13
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_28)
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+17
	.byte	chr_bg::pipes+18
	.byte	chr_bg::pipes+18
	.byte	chr_bg::pipes+18
	:

	.byte	NMI_LIST_END
