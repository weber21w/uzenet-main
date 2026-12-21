.include	"sys/ppu.i"

.include	"const.i"
.include	"chr_ext.i"
.include	"charmap.menu.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; dlist_title_menu_kt - title screen menu
	.export	dlist_title_menu_kt
dlist_title_menu_kt:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_2)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::menu_border_a+0
	.byte	chr_title_bg::menu_border_a+1
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_4)
	.byte	NMI_REPEAT|24, chr_title_bg::menu_border_a+2

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_28)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::menu_border_a+3
	.byte	chr_title_bg::menu_border_a+4
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::blank_00
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_2)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::menu_border_c+0
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_3)
	.byte	NMI_REPEAT|6, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_9)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::dakuten_lo
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_10)
	.byte	NMI_REPEAT|6, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_16)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::dakuten_lo
	.byte	' '
	.byte	chr_title_bg::dakuten_lo
	.byte	' '
	.byte	chr_title_bg::dakuten_lo
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_21)
	.byte	NMI_REPEAT|8, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_29)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::menu_border_c+1
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_2)
	.byte	NMI_INC_ROW|NMI_REPEAT|17, chr_title_bg::menu_border_c+2

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_3)
	.byte	NMI_REPEAT|4, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_7)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::kata_o
	.byte	chr_title_bg::kata_ri
	.byte	chr_title_bg::kata_ji
	.byte	chr_title_bg::kata_na
	.byte	chr_title_bg::kata_ru
	.byte	' '
	.byte	chr_title_bg::kata_ma
	.byte	chr_title_bg::kata_ri
	.byte	chr_title_bg::kata_o
	.byte	chr_title_bg::kata_fu
	.byte	chr_title_bg::kata_ra
	.byte	chr_title_bg::kata_sa
	.byte	chr_title_bg::kana_dash
	.byte	chr_title_bg::kata_su
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_21)
	.byte	NMI_REPEAT|8, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_29)
	.byte	NMI_INC_ROW|NMI_REPEAT|17, chr_title_bg::menu_border_c+3

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_3)
	.byte	NMI_REPEAT|26, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_3)
	.byte	NMI_REPEAT|7, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_10)
	.byte	(:++)-(:+)
	: .byte	"1 PLAYER GAME"
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_23)
	.byte	NMI_REPEAT|6, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_3)
	.byte	NMI_REPEAT|26, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_3)
	.byte	NMI_REPEAT|7, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_10)
	.byte	(:++)-(:+)
	: .byte	"2 PLAYER GAME"
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_23)
	.byte	NMI_REPEAT|6, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_3)
	.byte	NMI_REPEAT|26, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_3)
	.byte	NMI_REPEAT|14, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_8)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::dakuten_lo
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_17)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::dakuten_lo
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_18)
	.byte	NMI_REPEAT|11, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_3)
	.byte	NMI_REPEAT|4, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_7)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::hira_na
	.byte	chr_title_bg::hira_ka
	.byte	chr_title_bg::hira_ta
	.byte	chr_title_bg::hira_ni
	.byte	chr_title_bg::hira_e
	.byte	chr_title_bg::hira_n
	.byte	' '
	.byte	chr_title_bg::kata_wa
	.byte	chr_title_bg::kana_dash
	.byte	chr_title_bg::kata_ru
	.byte	chr_title_bg::kata_to
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_18)
	.byte	NMI_REPEAT|11, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_3)
	.byte	NMI_REPEAT|26, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_3)
	.byte	NMI_REPEAT|7, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_10)
	.byte	(:++)-(:+)
	: .byte	"1 PLAYER GAME"
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_23)
	.byte	NMI_REPEAT|6, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_3)
	.byte	NMI_REPEAT|26, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_3)
	.byte	NMI_REPEAT|7, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_10)
	.byte	(:++)-(:+)
	: .byte	"2 PLAYER GAME"
	.byte	chr_title_bg::blank_02
	.byte	chr_title_bg::blank_02
	.byte	chr_title_bg::shellcreeper_b+0
	.byte	chr_title_bg::shellcreeper_b+1
	.byte	chr_title_bg::shellcreeper_b+2
	.byte	chr_title_bg::blank_02
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_3)
	.byte	NMI_REPEAT|21, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_24)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::shellcreeper_b+3
	.byte	chr_title_bg::shellcreeper_c+0
	.byte	chr_title_bg::shellcreeper_c+1
	.byte	chr_title_bg::shellcreeper_c+2
	.byte	chr_title_bg::blank_02
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_3)
	.byte	NMI_REPEAT|20, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_23)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::shellcreeper_c+3
	.byte	chr_title_bg::shellcreeper_c+4
	.byte	chr_title_bg::shellcreeper_c+5
	.byte	chr_title_bg::shellcreeper_c+6
	.byte	chr_title_bg::shellcreeper_c+7
	.byte	chr_title_bg::blank_02
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_3)
	.byte	NMI_REPEAT|7, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_10)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::hira_na
	.byte	chr_title_bg::hira_ma
	.byte	chr_title_bg::hira_e
	.byte	chr_title_bg::hira_to
	.byte	chr_title_bg::hira_u
	.byte	chr_title_bg::hira_ro
	.byte	chr_title_bg::hira_ku
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_17)
	.byte	NMI_REPEAT|6, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_23)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::shellcreeper_c+8
	.byte	chr_title_bg::shellcreeper_c+9
	.byte	chr_title_bg::shellcreeper_d+0
	.byte	chr_title_bg::shellcreeper_d+1
	.byte	chr_title_bg::blank_02
	.byte	chr_title_bg::blank_02
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_3)
	.byte	NMI_REPEAT|20, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_23)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::shellcreeper_d+2
	.byte	chr_title_bg::shellcreeper_d+3
	.byte	chr_title_bg::shellcreeper_d+4
	.byte	chr_title_bg::shellcreeper_e+0
	.byte	chr_title_bg::blank_02
	.byte	chr_title_bg::blank_02
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_3)
	.byte	NMI_REPEAT|7, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_10)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::hira_o
	.byte	chr_title_bg::hira_shi
	.byte	chr_title_bg::hira_ra
	.byte	chr_title_bg::hira_se
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_14)
	.byte	NMI_REPEAT|10, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_24)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::shellcreeper_e+1
	.byte	chr_title_bg::shellcreeper_a+0
	.byte	chr_title_bg::shellcreeper_f+0
	.byte	chr_title_bg::blank_02
	.byte	chr_title_bg::blank_02
	.byte	chr_title_bg::menu_border_c+3
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_2)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::menu_border_c+4
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_3)
	.byte	NMI_REPEAT|26, ' '

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_29)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::menu_border_c+5
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_2)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::menu_border_b+0
	.byte	chr_title_bg::menu_border_b+1
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_4)
	.byte	NMI_REPEAT|24, chr_title_bg::menu_border_b+2

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_28)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::menu_border_b+3
	.byte	chr_title_bg::menu_border_b+4
	:

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$8)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_2)
	:

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$F)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_2)
	:

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$17)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_2)
	:

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$1F)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	:

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$20)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_2)
	:

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$26)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_2)
	:

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$29)
	.byte	NMI_REPEAT|4, PPU_BG_COLOR_LINE_0_ALL

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$2D)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_2)
	:

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$31)
	.byte	NMI_REPEAT|6, ((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$37)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	:

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$38)
	.byte	NMI_REPEAT|8, ((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)

	.byte	NMI_LIST_END_FDS
