.include	"sys/ppu.i"

.include	"const.i"
.include	"chr.i"
.include	"charmap.i"

	.export	dlist_cutscene_base_shellcreeper
dlist_cutscene_base_shellcreeper:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_10
	.byte	(:++)-(:+)
	: .byte	"SHELLCREEPER"
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_9
	.byte	NMI_REPEAT|23, chr_bg::platform+1

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_26+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_27+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_28+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_29+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$0
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|(PPU_BG_COLOR_LINE_0<<0))
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_0<<2)|(PPU_BG_COLOR_LINE_0<<0))
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|(PPU_BG_COLOR_LINE_0<<0))
	.byte	PPU_BG_COLOR_LINE_0_ALL
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$20
	.byte	NMI_REPEAT|8, PPU_BG_COLOR_LINE_0_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$28
	.byte	NMI_REPEAT|8, PPU_BG_COLOR_LINE_0_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$30
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_1<<2)|(PPU_BG_COLOR_LINE_1<<0))
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_1<<2)|(PPU_BG_COLOR_LINE_1<<0))
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	:

	.byte	NMI_LIST_END

	.byte	NMI_LIST_END

	.export	dlist_cutscene_base_sidestepper
dlist_cutscene_base_sidestepper:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_10
	.byte	(:++)-(:+)
	: .byte	"SIDESTEPPER"
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_9
	.byte	NMI_REPEAT|23, chr_bg::platform+2

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_26+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_27+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_28+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_29+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$30
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$0
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|(PPU_BG_COLOR_LINE_0<<0))
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_0<<2)|(PPU_BG_COLOR_LINE_0<<0))
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|(PPU_BG_COLOR_LINE_0<<0))
	.byte	PPU_BG_COLOR_LINE_0_ALL
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$20
	.byte	NMI_REPEAT|8, PPU_BG_COLOR_LINE_2_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$28
	.byte	NMI_REPEAT|8, PPU_BG_COLOR_LINE_2_ALL

	.byte	NMI_LIST_END

	.export	dlist_cutscene_base_fighterfly
dlist_cutscene_base_fighterfly:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_11
	.byte	(:++)-(:+)
	: .byte	"FIGHTERFLY"
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_9
	.byte	NMI_REPEAT|23, chr_bg::platform+3

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_26+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_27+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_28+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_29+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$0
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|(PPU_BG_COLOR_LINE_0<<0))
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_0<<2)|(PPU_BG_COLOR_LINE_0<<0))
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|(PPU_BG_COLOR_LINE_0<<0))
	.byte	PPU_BG_COLOR_LINE_0_ALL
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$20
	.byte	NMI_REPEAT|8, PPU_BG_COLOR_LINE_3_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$28
	.byte	NMI_REPEAT|8, PPU_BG_COLOR_LINE_3_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$30
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_1<<2)|(PPU_BG_COLOR_LINE_1<<0))
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_1<<2)|(PPU_BG_COLOR_LINE_1<<0))
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	:

	.byte	NMI_LIST_END

	.export	dlist_cutscene_base_slipice
dlist_cutscene_base_slipice:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	"SLIPICE"
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_3
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+25
	.byte	chr_bg::pipes+24
	.byte	chr_bg::pipes+3
	.byte	chr_bg::pipes+23
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+8
	.byte	chr_bg::pipes+29
	.byte	chr_bg::pipes+28
	.byte	chr_bg::pipes+14
	.byte	chr_bg::pipes+27
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+36
	.byte	chr_bg::pipes+34
	.byte	chr_bg::pipes+33
	.byte	chr_bg::pipes+19
	.byte	chr_bg::pipes+32
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+18
	.byte	chr_bg::pipes+18
	.byte	chr_bg::pipes+38
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_0+PPU_BG_COL_0
	.byte	NMI_INC_ROW|NMI_REPEAT|26, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_0+PPU_BG_COL_1
	.byte	NMI_INC_ROW|NMI_REPEAT|26, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_0+PPU_BG_COL_30
	.byte	NMI_INC_ROW|NMI_REPEAT|26, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_0+PPU_BG_COL_31
	.byte	NMI_INC_ROW|NMI_REPEAT|26, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+0
	.byte	chr_bg::pipes+3
	.byte	chr_bg::pipes+1
	.byte	chr_bg::pipes+2
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+4
	.byte	chr_bg::pipes+14
	.byte	chr_bg::pipes+5
	.byte	chr_bg::pipes+6
	.byte	chr_bg::pipes+8
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+9
	.byte	chr_bg::pipes+19
	.byte	chr_bg::pipes+10
	.byte	chr_bg::pipes+11
	.byte	chr_bg::pipes+13
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+15
	.byte	chr_bg::pipes+16
	.byte	chr_bg::pipes+18
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+8
	.byte	chr_bg::pipes+8
	.byte	chr_bg::pipes+30
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+36
	.byte	chr_bg::pipes+36
	.byte	chr_bg::pipes+35
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+39
	.byte	chr_bg::pipes+39
	.byte	chr_bg::pipes+40
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+7
	.byte	chr_bg::pipes+8
	.byte	chr_bg::pipes+8
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+12
	.byte	chr_bg::pipes+13
	.byte	chr_bg::pipes+13
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_bg::pipes+17
	.byte	chr_bg::pipes+18
	.byte	chr_bg::pipes+18
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_8
	.byte	NMI_REPEAT|16, chr_bg::platform+4

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_26+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_27+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_28+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_29+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_bg::platform+0

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$0
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|(PPU_BG_COLOR_LINE_0<<0))
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_0<<2)|(PPU_BG_COLOR_LINE_0<<0))
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|(PPU_BG_COLOR_LINE_0<<0))
	.byte	PPU_BG_COLOR_LINE_0_ALL
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$0
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_0<<2)|(PPU_BG_COLOR_LINE_3<<0))
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$7
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_3<<2)|(PPU_BG_COLOR_LINE_0<<0))
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$8
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_0<<2)|(PPU_BG_COLOR_LINE_3<<0))
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$F
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_3<<2)|(PPU_BG_COLOR_LINE_0<<0))
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$10
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_1<<2)|(PPU_BG_COLOR_LINE_3<<0))
	.byte	PPU_BG_COLOR_LINE_1_ALL
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$16
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_1_ALL
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_3<<2)|(PPU_BG_COLOR_LINE_1<<0))
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$18
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_1<<2)|(PPU_BG_COLOR_LINE_3<<0))
	.byte	PPU_BG_COLOR_LINE_1_ALL
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$1E
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_1_ALL
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_3<<2)|(PPU_BG_COLOR_LINE_1<<0))
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$20
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_1<<2)|(PPU_BG_COLOR_LINE_3<<0))
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$27
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_3<<2)|(PPU_BG_COLOR_LINE_1<<0))
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$28
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_1<<2)|(PPU_BG_COLOR_LINE_3<<0))
	.byte	PPU_BG_COLOR_LINE_1_ALL
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$2E
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_1_ALL
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_3<<2)|(PPU_BG_COLOR_LINE_1<<0))
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$21
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$30
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	:

	.byte	NMI_LIST_END
; ----------------------------------------------------------------------
	.export	dlist_cutscene_enemy_harm_shellcreeper
dlist_cutscene_enemy_harm_shellcreeper:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_10
	.byte	(:++)-(:+)
	: .byte	"SHELLCREEPER"
	:

	.byte	NMI_LIST_END

	.export	dlist_cutscene_demonstration
dlist_cutscene_demonstration:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_10
	.byte	(:++)-(:+)
	: .byte	"DEMONSTRATION"
	:

	.byte	NMI_LIST_END

	.export	dlist_cutscene_demonstration_blank
dlist_cutscene_demonstration_blank:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_10
	.byte	(:++)-(:+)
	: .byte	"             "
	:

	.byte	NMI_LIST_END

	.export	dlist_cutscene_jumpup_blank
dlist_cutscene_jumpup_blank:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	"       "
	:

	.byte	NMI_LIST_END

	.export	dlist_cutscene_jumpup
dlist_cutscene_jumpup:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	"JUMPUP!"
	:

	.byte	NMI_LIST_END

	.export	dlist_cutscene_shellcreeper_hit_a
dlist_cutscene_shellcreeper_hit_a:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_7
	.byte	(:++)-(:+)
	: .byte	"1", chr_bg::pipes+22
	.byte	"HIT", chr_bg::pipes+22
	.byte	"FLIPS", chr_bg::pipes+22
	.byte	"IT", chr_bg::pipes+22
	.byte	"OVER!"
	:

	.byte	NMI_LIST_END

	.export	dlist_cutscene_shellcreeper_hit_a_blank
dlist_cutscene_shellcreeper_hit_a_blank:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_7
	.byte	(:++)-(:+)
	: .byte	"                    "
	:

	.byte	NMI_LIST_END

	.export	dlist_cutscene_enemy_kick_off
dlist_cutscene_enemy_kick_off:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	"KICK", chr_bg::pipes+22
	.byte	"OFF"
	:

	.byte	NMI_LIST_END

	.export	dlist_cutscene_enemy_upside_down
dlist_cutscene_enemy_upside_down:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	"WHEN", chr_bg::pipes+22
	.byte	"UPSIDE", chr_bg::pipes+22
	.byte	"DOWN!"
	:

	.byte	NMI_LIST_END

	.export	dlist_cutscene_enemy_harm_sidestepper
dlist_cutscene_enemy_harm_sidestepper:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_10
	.byte	(:++)-(:+)
	: .byte	"SIDESTEPPER"
	:

	.byte	NMI_LIST_END

	.export	dlist_cutscene_sidestepper_hit_a
dlist_cutscene_sidestepper_hit_a:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_5
	.byte	(:++)-(:+)
	: .byte	chr_bg::period_comma
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_13
	.byte	(:++)-(:+)
	: .byte	chr_bg::period_comma
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	"1ST", chr_bg::pipes+22
	.byte	"HIT", chr_bg::pipes+22
	.byte	"MAKES", chr_bg::pipes+22
	.byte	"IT", chr_bg::pipes+22
	.byte	"MAD!"
	:

	.byte	NMI_LIST_END

	.export	dlist_cutscene_sidestepper_hit_a_blank
dlist_cutscene_sidestepper_hit_a_blank:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_5
	.byte	(:++)-(:+)
	: .byte	" "
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_13
	.byte	(:++)-(:+)
	: .byte	" "
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	"                     "
	:

	.byte	NMI_LIST_END

	.export	dlist_cutscene_sidestepper_hit_a_misc
dlist_cutscene_sidestepper_hit_a_misc:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_18
	.byte	(:++)-(:+)
	: .byte	"1ST", chr_bg::pipes+22
	.byte	"HIT"
	:

	.byte	NMI_LIST_END

	.export	dlist_cutscene_sidestepper_hit_a_misc_blank
dlist_cutscene_sidestepper_hit_a_misc_blank:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_18
	.byte	(:++)-(:+)
	: .byte	"       "
	:

	.byte	NMI_LIST_END

	.export	dlist_cutscene_sidestepper_hit_b
dlist_cutscene_sidestepper_hit_b:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_bg::period_comma
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_10
	.byte	(:++)-(:+)
	: .byte	chr_bg::period_comma
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_3
	.byte	(:++)-(:+)
	: .byte	"2ND", chr_bg::pipes+22
	.byte	"HIT", chr_bg::pipes+22
	.byte	"FLIPS", chr_bg::pipes+22
	.byte	"IT", chr_bg::pipes+22
	.byte	"OVER!"
	:

	.byte	NMI_LIST_END

	.export	dlist_cutscene_sidestepper_hit_b_blank
dlist_cutscene_sidestepper_hit_b_blank:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	" "
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_10
	.byte	(:++)-(:+)
	: .byte	" "
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_3
	.byte	(:++)-(:+)
	: .byte	"                      "
	:

	.byte	NMI_LIST_END

	.export	dlist_cutscene_enemy_harm_fighterfly
dlist_cutscene_enemy_harm_fighterfly:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_11
	.byte	(:++)-(:+)
	: .byte	"FIGHTERFLY"
	:

	.byte	NMI_LIST_END

	.export	dlist_cutscene_fighterfly_hit_a
dlist_cutscene_fighterfly_hit_a:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_4
	.byte	(:++)-(:+)
	: .byte	"ONLY", chr_bg::pipes+22
	.byte	"WHEN", chr_bg::pipes+22
	.byte	"TOUCHING", chr_bg::pipes+22
	.byte	"FLOOR!"
	:

	.byte	NMI_LIST_END

	.export	dlist_cutscene_fighterfly_hit_a_blank
dlist_cutscene_fighterfly_hit_a_blank:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_4
	.byte	(:++)-(:+)
	: .byte	"                         "
	:

	.byte	NMI_LIST_END

	.export	dlist_cutscene_enemy_harm_slipice
dlist_cutscene_enemy_harm_slipice:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	"SLIPICE"
	:

	.byte	NMI_LIST_END
