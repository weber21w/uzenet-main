.include	"sys/ppu.i"

.include	"const.i"
.include	"chr_ext.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
	.export	kt_dlist_slot_window
kt_dlist_slot_window:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_13
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+2
	.byte	chr_slot_bg::scenery+3
	.byte	chr_slot_bg::scenery+28
	.byte	chr_slot_bg::scenery+29
	.byte	chr_slot_bg::scenery+4
	.byte	chr_slot_bg::scenery+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_13
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+18
	.byte	chr_slot_bg::scenery+19
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+20
	.byte	chr_slot_bg::scenery+21
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_13
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+34
	.byte	chr_slot_bg::scenery+35
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+36
	.byte	chr_slot_bg::scenery+37
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_13
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+50
	.byte	chr_slot_bg::scenery+51
	.byte	chr_slot_bg::scenery+32
	.byte	chr_slot_bg::scenery+32
	.byte	chr_slot_bg::scenery+52
	.byte	chr_slot_bg::scenery+53
	:

	.byte	NMI_LIST_END_FDS
