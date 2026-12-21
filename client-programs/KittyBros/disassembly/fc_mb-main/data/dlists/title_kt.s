.include	"sys/ppu.i"

.include	"const.i"
.include	"charmap.titl.i"
.include	"chr_ext.i"
.include	"title.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; dlist_title_screen - title screen logo and text
	.export	dlist_title_screen_kt
dlist_title_screen_kt:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_3)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::border_kt+0
	.byte	chr_title_bg::border_kt+1
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_5)
	.byte	NMI_REPEAT|10, chr_title_bg::border_kt+2

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_16)
	.byte	NMI_REPEAT|10, chr_title_bg::border_kt+2

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_26)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::border_kt+3
	.byte	chr_title_bg::border_kt+4
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_3)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::border_kt+5
	.byte	chr_title_bg::border_kt+6
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_26)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::border_kt+7
	.byte	chr_title_bg::border_kt+8
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_10)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::kaettekita_a+0
	.byte	chr_title_bg::kaettekita_a+1
	.byte	chr_title_bg::kaettekita_a+2
	.byte	chr_title_bg::kaettekita_a+3
	.byte	chr_title_bg::kaettekita_a+4
	.byte	chr_title_bg::kaettekita_a+5
	.byte	chr_title_bg::kaettekita_a+6
	.byte	chr_title_bg::kaettekita_a+7
	.byte	chr_title_bg::kaettekita_a+8
	.byte	chr_title_bg::kaettekita_a+9
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_27)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::border_kt+10
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_10)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::kaettekita_b+0
	.byte	chr_title_bg::kaettekita_b+1
	.byte	chr_title_bg::kaettekita_b+2
	.byte	chr_title_bg::kaettekita_b+3
	.byte	chr_title_bg::kaettekita_b+4
	.byte	chr_title_bg::kaettekita_b+5
	.byte	chr_title_bg::kaettekita_b+6
	.byte	chr_title_bg::kaettekita_b+7
	.byte	chr_title_bg::kaettekita_b+8
	.byte	chr_title_bg::kaettekita_b+9
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_27)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::border_kt+10
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_6)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+1
	.byte	chr_title_bg::logo_kt+1
	.byte	chr_title_bg::logo_kt+3
	.byte	chr_title_bg::logo_kt+1
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+1
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+3
	.byte	chr_title_bg::logo_kt+1
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+1
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+1
	.byte	chr_title_bg::logo_kt+3
	.byte	chr_title_bg::logo_kt+1
	.byte	chr_title_bg::logo_kt+3
	.byte	chr_title_bg::logo_kt+1
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_6)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+5
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+5
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+5
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+5
	.byte	chr_title_bg::logo_kt+8
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_6)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::blank_03
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+4
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+5
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+4
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+4
	.byte	chr_title_bg::logo_kt+5
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+6
	.byte	chr_title_bg::logo_kt+1
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_6)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+5
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+5
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+5
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+9
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::border_kt+10
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_6)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+5
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+6
	.byte	chr_title_bg::logo_kt+7
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+7
	.byte	chr_title_bg::logo_kt+0
	.byte	chr_title_bg::logo_kt+2
	.byte	chr_title_bg::logo_kt+6
	.byte	chr_title_bg::logo_kt+7
	.byte	chr_title_bg::logo_kt+6
	.byte	chr_title_bg::logo_kt+7
	.byte	chr_title_bg::logo_kt+10
	.byte	chr_title_bg::blank_00
	.byte	chr_title_bg::border_kt+10
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_3)
	.byte	NMI_INC_ROW|NMI_REPEAT|2, chr_title_bg::border_kt+9

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_3)
	.byte	NMI_INC_ROW|NMI_REPEAT|2, chr_title_bg::border_kt+9

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_3)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::border_kt+11
	.byte	chr_title_bg::border_kt+12
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_26)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::border_kt+13
	.byte	chr_title_bg::border_kt+14
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_3)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::border_kt+15
	.byte	chr_title_bg::border_kt+16
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_5)
	.byte	NMI_REPEAT|10, chr_title_bg::border_kt+17

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_16)
	.byte	NMI_REPEAT|10, chr_title_bg::border_kt+17

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_26)
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::border_kt+18
	.byte	chr_title_bg::border_kt+19
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_11)
	.byte	(:++)-(:+)
	: .byte	"PUSH START"
	:

	.dbyt	(PPU_VRAM_BG1+TITLE_COPYRIGHT_ROW+TITLE_COPYRIGHT_COL)
	.byte	(:++)-(:+)
	: .byte	"c1983,1988 NINTENDO"
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_27+PPU_BG_COL_17)
	.byte	(:++)-(:+)
	: .byte	"NAGATANIEN"
	:

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$8)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_2)
	:

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$F)
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_2)
	:

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$16)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_0)
	:

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$20)
	.byte	NMI_REPEAT|8, PPU_BG_COLOR_LINE_2_ALL

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$31)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	:

	.byte	NMI_LIST_END_FDS
