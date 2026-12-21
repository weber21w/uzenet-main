.include	"sys/ppu.i"

.include	"const.i"
.include	"chr_ext.i"
.include	"charmap.oshi.i"

.segment	"PRG_OSHIRASE_CODE"

; ----------------------------------------------------------------------
	.export	dlist_info_screen
dlist_info_screen:
	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$0
	.byte	NMI_REPEAT|32, PPU_BG_COLOR_LINE_0_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$20
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	:

	.dbyt	PPU_VRAM_COLOR
	.byte	(:++)-(:+)
	: .byte	PPU_COLOR_BLUE1, PPU_COLOR_GREY3,   PPU_COLOR_MAGENTA1, PPU_COLOR_PITCH0
	.byte	PPU_COLOR_BLUE1, PPU_COLOR_GREY3,   PPU_COLOR_RED1,     PPU_COLOR_RED0
	.byte	PPU_COLOR_BLUE1, PPU_COLOR_GREY3,   PPU_COLOR_YGREEN2,  PPU_COLOR_YGREEN1
	.byte	PPU_COLOR_BLUE1, PPU_COLOR_RED2,    PPU_COLOR_RED1,     PPU_COLOR_PITCH0
	.byte	PPU_COLOR_BLUE1, PPU_COLOR_RED1,    PPU_COLOR_ORANGE3,  PPU_COLOR_ORANGE2
	.byte	PPU_COLOR_BLUE1, PPU_COLOR_GREY3,   PPU_COLOR_ORANGE2,  PPU_COLOR_BLUE1
	.byte	PPU_COLOR_BLUE1, PPU_COLOR_ORANGE3, PPU_COLOR_GREEN1,   PPU_COLOR_PITCH0
	.byte	PPU_COLOR_BLUE1, PPU_COLOR_GREY3,   PPU_COLOR_AZURE2,   PPU_COLOR_PITCH0
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::border_a+0
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_3
	.byte	NMI_REPEAT|27, chr_oshirase_b::border_a+1

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::border_a+2
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::border_a+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_3
	.byte	NMI_REPEAT|27, chr_oshirase_b::border_a+4

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::border_a+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_2
	.byte	NMI_INC_ROW|NMI_REPEAT|12, chr_oshirase_b::border_a+6

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_29
	.byte	NMI_INC_ROW|NMI_REPEAT|12, chr_oshirase_b::border_a+7

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_7
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::dakuten_lo
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_18
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::dakuten_lo
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_5
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::paren_left
	.byte	chr_oshirase_b::hira_na
	.byte	chr_oshirase_b::hira_ka
	.byte	chr_oshirase_b::hira_ta
	.byte	chr_oshirase_b::hira_ni
	.byte	chr_oshirase_b::hira_e
	.byte	chr_oshirase_b::hira_n
	.byte	chr_oshirase_b::hira_no
	.byte	chr_oshirase_b::hira_su
	.byte	chr_oshirase_b::hira_te
	.byte	chr_oshirase_b::hira_ki
	.byte	chr_oshirase_b::hira_na
	.byte	chr_oshirase_b::kata_i
	.byte	chr_oshirase_b::kata_he
	.byte	chr_oshirase_b::kata_n
	.byte	chr_oshirase_b::kata_to
	.byte	chr_oshirase_b::hira_no
	.byte	chr_oshirase_b::hira_o
	.byte	chr_oshirase_b::hira_shi
	.byte	chr_oshirase_b::hira_ra
	.byte	chr_oshirase_b::hira_se
	.byte	chr_oshirase_b::paren_right
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_6
	.byte	NMI_REPEAT|20, chr_oshirase_b::dash

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_10
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_oshirase_b::border_a+8
	.byte	chr_oshirase_b::border_a+10
	.byte	chr_oshirase_b::border_a+12
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_11
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_oshirase_b::border_a+9
	.byte	chr_oshirase_b::border_a+11
	.byte	chr_oshirase_b::border_a+13
	.byte	chr_oshirase_b::border_a+14
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_28
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_oshirase_b::platform+2
	.byte	chr_oshirase_b::platform+18
	.byte	chr_oshirase_b::platform+4
	.byte	chr_oshirase_b::platform+20
	.byte	chr_oshirase_b::platform+6
	.byte	chr_oshirase_b::platform+22
	.byte	chr_oshirase_b::platform+8
	.byte	chr_oshirase_b::platform+24
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_29
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_oshirase_b::platform+3
	.byte	chr_oshirase_b::platform+19
	.byte	chr_oshirase_b::platform+5
	.byte	chr_oshirase_b::platform+21
	.byte	chr_oshirase_b::platform+7
	.byte	chr_oshirase_b::platform+23
	.byte	chr_oshirase_b::platform+9
	.byte	chr_oshirase_b::platform+25
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_30
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_oshirase_b::platform+10
	.byte	chr_oshirase_b::platform+26
	.byte	chr_oshirase_b::platform+11
	.byte	chr_oshirase_b::platform+27
	.byte	chr_oshirase_b::platform+12
	.byte	chr_oshirase_b::platform+28
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_31
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_oshirase_b::platform+13
	.byte	chr_oshirase_b::platform+29
	.byte	chr_oshirase_b::platform+14
	.byte	chr_oshirase_b::platform+30
	.byte	chr_oshirase_b::platform+15
	.byte	chr_oshirase_b::platform+31
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_26+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_27+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_28+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	.byte	chr_oshirase_b::platform+0
	.byte	chr_oshirase_b::platform+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_29+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	.byte	chr_oshirase_b::platform+16
	.byte	chr_oshirase_b::platform+17
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
	.export	info_proc_dlist_blank_a
info_proc_dlist_blank_a:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.byte	NMI_LIST_END_FDS

	.export	info_proc_dlist_blank_b
info_proc_dlist_blank_b:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.byte	NMI_LIST_END_FDS

	.export	info_proc_dlist_blank_c
info_proc_dlist_blank_c:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.byte	NMI_LIST_END_FDS

	.export	info_proc_dlist_blank_d
info_proc_dlist_blank_d:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.byte	NMI_LIST_END_FDS

	.export	info_proc_dlist_blank_e
info_proc_dlist_blank_e:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.byte	NMI_LIST_END_FDS
