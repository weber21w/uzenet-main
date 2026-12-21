.include	"sys/ppu.i"

.include	"const.i"
.include	"chr_ext.i"
.include	"charmap.menu.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
	.export	dlist_flip_menu
dlist_flip_menu:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_0+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+12
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_0+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+13
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_1+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+12
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_1+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+13
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_2+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+1
	.byte	chr_title_bg::flip_screen+1
	.byte	chr_title_bg::flip_screen+2
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::flip_screen+12
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_2+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+13
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::flip_screen+0
	.byte	chr_title_bg::flip_screen+1
	.byte	chr_title_bg::flip_screen+1
	.byte	chr_title_bg::flip_screen+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+4
	.byte	chr_title_bg::flip_screen+4
	.byte	chr_title_bg::flip_screen+5
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::flip_screen+12
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+13
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::flip_screen+3
	.byte	chr_title_bg::flip_screen+4
	.byte	chr_title_bg::flip_screen+4
	.byte	chr_title_bg::flip_screen+4
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+7
	.byte	chr_title_bg::flip_screen+7
	.byte	chr_title_bg::flip_screen+8
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::flip_screen+12
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+13
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::flip_screen+6
	.byte	chr_title_bg::flip_screen+7
	.byte	chr_title_bg::flip_screen+7
	.byte	chr_title_bg::flip_screen+7
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_5
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_border+0
	.byte	chr_title_bg::flip_border+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_7
	.byte	NMI_REPEAT|18, chr_title_bg::flip_border+2

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_border+3
	.byte	chr_title_bg::flip_border+4
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_5
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_border+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_6
	.byte	NMI_REPEAT|20, chr_title_bg::blank_02

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_26
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_border+9
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_5
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_border+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_6
	.byte	NMI_REPEAT|20, chr_title_bg::blank_02

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_26
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_border+9
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_5
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_border+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_6
	.byte	NMI_REPEAT|20, chr_title_bg::blank_02

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_26
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_border+9
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_5
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_border+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_6
	.byte	NMI_REPEAT|20, chr_title_bg::blank_02

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_26
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_border+9
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_5
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_border+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_6
	.byte	NMI_REPEAT|20, chr_title_bg::blank_02

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_26
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_border+9
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_5
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_border+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_6
	.byte	NMI_REPEAT|20, chr_title_bg::blank_02

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_26
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_border+9
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_5
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_border+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_6
	.byte	NMI_REPEAT|20, chr_title_bg::blank_02

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_26
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_border+9
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_5
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_border+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_6
	.byte	NMI_REPEAT|20, chr_title_bg::blank_02

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_26
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_border+9
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_5
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_border+6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_6
	.byte	NMI_REPEAT|20, chr_title_bg::flip_border+7

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_26
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_border+8
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_0
	.byte	NMI_REPEAT|6, chr_title_bg::flip_screen+1

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+2
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+0
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_26
	.byte	NMI_REPEAT|6, chr_title_bg::flip_screen+1

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_0
	.byte	NMI_REPEAT|6, chr_title_bg::flip_screen+4

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_7
	.byte	NMI_REPEAT|18, chr_title_bg::blank_00

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_26
	.byte	NMI_REPEAT|6, chr_title_bg::flip_screen+4

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_0
	.byte	NMI_REPEAT|6, chr_title_bg::flip_screen+7

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+8
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_26
	.byte	NMI_REPEAT|6, chr_title_bg::flip_screen+7

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_4
	.byte	NMI_REPEAT|11, chr_title_bg::flip_screen+10

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_21
	.byte	NMI_REPEAT|7, chr_title_bg::flip_screen+10

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_19
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::dakuten_lo
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_9
	.byte	(:++)-(:+)
	: .byte	'B'
	.byte	chr_title_bg::hira_me
	.byte	chr_title_bg::hira_n
	.byte	chr_title_bg::hira_wo
	.byte	chr_title_bg::hira_se
	.byte	chr_title_bg::hira_tsu_sm
	.byte	chr_title_bg::hira_to
	.byte	chr_title_bg::hira_shi
	.byte	chr_title_bg::hira_te
	.byte	chr_title_bg::hira_ku
	.byte	chr_title_bg::hira_ta
	.byte	chr_title_bg::hira_sa
	.byte	chr_title_bg::hira_i
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_0
	.byte	NMI_REPEAT|4, chr_title_bg::flip_screen+1

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_4
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+2
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+0
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_28
	.byte	NMI_REPEAT|4, chr_title_bg::flip_screen+1

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_0
	.byte	NMI_REPEAT|4, chr_title_bg::flip_screen+4

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_4
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_28
	.byte	NMI_REPEAT|4, chr_title_bg::flip_screen+4

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_0
	.byte	NMI_REPEAT|4, chr_title_bg::flip_screen+7

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_4
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+8
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::flip_screen+6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_28
	.byte	NMI_REPEAT|4, chr_title_bg::flip_screen+7

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_26+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_title_bg::flip_screen+9

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_27+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_title_bg::flip_screen+9

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_28+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_title_bg::flip_screen+9

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_29+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_title_bg::flip_screen+9

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$0
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_1_ALL
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$1
	.byte	NMI_REPEAT|6, PPU_BG_COLOR_LINE_3_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$7
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_1_ALL
	.byte	PPU_BG_COLOR_LINE_1_ALL
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$9
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$A
	.byte	NMI_REPEAT|4, ((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$E
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$F
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_3)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$12
	.byte	NMI_REPEAT|4, ((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$16
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_2)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_3)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$1A
	.byte	NMI_REPEAT|4, ((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$1E
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_2)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$20
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_1_ALL
	.byte	PPU_BG_COLOR_LINE_1_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	PPU_BG_COLOR_LINE_1_ALL
	.byte	PPU_BG_COLOR_LINE_1_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_1)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$32
	.byte	NMI_REPEAT|4, PPU_BG_COLOR_LINE_2_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$36
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$38
	.byte	NMI_REPEAT|8, ((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)

	.byte	NMI_LIST_END_FDS
