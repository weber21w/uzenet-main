.include	"sys/ppu.i"

.include	"const.i"
.include	"chr.i"
.include	"charmap.i"
.include	"title.i"

; ----------------------------------------------------------------------
; dlist_title_screen - title screen logo, options, and info
	.export	dlist_title_screen
dlist_title_screen:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_3)
	.byte	(:++)-(:+)
	: .byte	chr_bg::title_border+0
	.byte	chr_bg::title_border+4
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_3)
	.byte	(:++)-(:+)
	: .byte	chr_bg::title_border+1
	.byte	chr_bg::title_border+3
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_26)
	.byte	(:++)-(:+)
	: .byte	chr_bg::title_border+6
	.byte	chr_bg::title_border+8
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_26)
	.byte	(:++)-(:+)
	: .byte	chr_bg::title_border+7
	.byte	chr_bg::title_border+9
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_3)
	.byte	(:++)-(:+)
	: .byte	chr_bg::title_border+10
	.byte	chr_bg::title_border+12
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_3)
	.byte	(:++)-(:+)
	: .byte	chr_bg::title_border+11
	.byte	chr_bg::title_border+13
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_26)
	.byte	(:++)-(:+)
	: .byte	chr_bg::title_border+14
	.byte	chr_bg::title_border+16
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_26)
	.byte	(:++)-(:+)
	: .byte	chr_bg::title_border+15
	.byte	chr_bg::title_border+17
	:
; ----------------
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_5)
	.byte	NMI_REPEAT|10, chr_bg::title_border+5

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_16)
	.byte	NMI_REPEAT|10, chr_bg::title_border+5

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_5)
	.byte	NMI_REPEAT|10, chr_bg::title_border+19

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_16)
	.byte	NMI_REPEAT|10, chr_bg::title_border+19
; ----------------
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_3)
	.byte	(:++)-(:+)
	: .byte	chr_bg::title_border+2
	.byte	chr_bg::blank
	.byte	chr_bg::blank
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+1
	.byte	chr_bg::title_logo+1
	.byte	chr_bg::title_logo+3
	.byte	chr_bg::title_logo+1
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+1
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+3
	.byte	chr_bg::title_logo+1
	.byte	chr_bg::blank
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+1
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+1
	.byte	chr_bg::title_logo+3
	.byte	chr_bg::title_logo+1
	.byte	chr_bg::title_logo+3
	.byte	chr_bg::title_logo+1
	.byte	chr_bg::blank
	.byte	chr_bg::blank
	.byte	chr_bg::title_border+18
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_6)
	.byte	(:++)-(:+)
	: .byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+6
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+6
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::blank
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+6
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+6
	.byte	chr_bg::title_logo+9
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_6)
	.byte	(:++)-(:+)
	: .byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+4
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+5
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+6
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::blank
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+5
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+5
	.byte	chr_bg::title_logo+6
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+7
	.byte	chr_bg::title_logo+1
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_6)
	.byte	(:++)-(:+)
	: .byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+6
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+6
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::blank
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+6
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+10
	.byte	chr_bg::title_logo+2
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_3)
	.byte	(:++)-(:+)
	: .byte	chr_bg::title_border+2
	.byte	chr_bg::blank
	.byte	chr_bg::blank
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+6
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+7
	.byte	chr_bg::title_logo+8
	.byte	chr_bg::blank
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+8
	.byte	chr_bg::title_logo+0
	.byte	chr_bg::title_logo+2
	.byte	chr_bg::title_logo+7
	.byte	chr_bg::title_logo+8
	.byte	chr_bg::title_logo+7
	.byte	chr_bg::title_logo+8
	.byte	chr_bg::title_logo+11
	.byte	chr_bg::blank
	.byte	chr_bg::title_border+18
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_9)
	.byte	(:++)-(:+)
	: .byte	"1 PLAYER GAME A"
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_9)
	.byte	(:++)-(:+)
	: .byte	"1 PLAYER GAME B"
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_9)
	.byte	(:++)-(:+)
	:
		.if	!.defined(ER)
		.byte	"2 PLAYER GAME A"
		.else
		.byte	"               "
		.endif
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_9)
	.byte	(:++)-(:+)
	:
		.if	!.defined(ER)
		.byte	"2 PLAYER GAME B"
		.else
		.byte	"               "
		.endif
	:

	.dbyt	(PPU_VRAM_BG1+TITLE_COPYRIGHT_ROW+TITLE_COPYRIGHT_COL)
	.byte	(:++)-(:+)
	:
		.byte	"c1983"

		.if	.defined(CLS)
			.byte	".c1988.c1993"
		.endif	; CLS

		.byte	" NINTENDO"

		.if	!.defined(CLS)
			.byte	" CO", chr_bg::period_comma, "LTD."
		.endif	; !CLS
	:

.if	!.defined(V2)
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_26+PPU_BG_COL_11)
	.byte	(:++)-(:+)
	:	.byte	"MADE IN JAPAN"
	:
.endif	; !V2

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$08)
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	:

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$18)
	.byte	NMI_REPEAT|8, PPU_BG_COLOR_LINE_3_ALL

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$20)
	.byte	NMI_REPEAT|16, PPU_BG_COLOR_LINE_1_ALL

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$30)
	.byte	NMI_REPEAT|8, PPU_BG_COLOR_LINE_2_ALL

	.byte	NMI_LIST_END
