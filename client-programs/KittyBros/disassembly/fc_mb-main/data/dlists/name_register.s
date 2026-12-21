.include	"sys/ppu.i"

.include	"const.i"
.include	"chr_ext.i"
.include	"charmap.oshi.i"

.segment	"PRG_OSHIRASE_CODE"

; ----------------------------------------------------------------------
; dlist_kt_name_reg - name registration dialog
	.export dlist_kt_name_reg
dlist_kt_name_reg:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_2+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::border_b+12
	.byte	chr_oshirase_b::border_b+15
	.byte	chr_oshirase_b::blank_00
	:  

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::border_b+13
	.byte	chr_oshirase_b::border_b+16
	.byte	chr_oshirase_b::border_b+15
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::border_b+14
	.byte	chr_oshirase_b::border_b+17
	.byte	chr_oshirase_b::border_b+18
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_10
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::border_b+0
	.byte	chr_oshirase_b::border_b+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_12
	.byte	NMI_REPEAT|7, chr_oshirase_b::border_b+2

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_19
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::border_b+3
	.byte	chr_oshirase_b::border_b+4
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_10
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::border_b+10
	.byte	chr_oshirase_b::kata_pu
	.byte	chr_oshirase_b::kata_re
	.byte	chr_oshirase_b::kata_i
	.byte	chr_oshirase_b::kata_ya
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::hira_to
	.byte	chr_oshirase_b::hira_u
	.byte	chr_oshirase_b::hira_ro
	.byte	chr_oshirase_b::hira_ku
	.byte	chr_oshirase_b::border_b+11
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_10
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::border_b+5
	.byte	chr_oshirase_b::border_b+6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_12
	.byte	NMI_REPEAT|7, chr_oshirase_b::border_b+7

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_19
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::border_b+8
	.byte	chr_oshirase_b::border_b+9
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_9
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::hira_na
	.byte	chr_oshirase_b::hira_ma
	.byte	chr_oshirase_b::hira_e
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kana_dash
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_9
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::hira_ne
	.byte	chr_oshirase_b::hira_n
	.byte	chr_oshirase_b::hira_re
	.byte	chr_oshirase_b::hira_i
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kana_dash
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_11
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::dakuten_lo
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_9
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::hira_se
	.byte	chr_oshirase_b::hira_i
	.byte	chr_oshirase_b::hira_he
	.byte	chr_oshirase_b::hira_tsu
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kana_dash
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_4
	.byte	NMI_REPEAT|25, chr_oshirase_b::border_b+2

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_4
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::hira_a
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_i
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_u
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_e
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_o
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_ma
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_mi
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_mu
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_me
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_mo
	.byte	chr_oshirase_b::blank
	.byte	"01234"
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_4
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::hira_ka
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_ki
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_ku
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_ke
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_ko
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_ya
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_yu
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_yo
	.byte	chr_oshirase_b::blank
	.byte	"56789"
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_4
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::hira_sa
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_shi
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_su
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_se
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_so
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_ra
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_ri
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_ru
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_re
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_ro
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_o
	.byte	chr_oshirase_b::hira_to
	.byte	chr_oshirase_b::hira_ko
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_4
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::hira_ta
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_chi
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_tsu
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_te
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_to
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_wa
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_wo
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_n
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::dakuten
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::handakuten
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_o
	.byte	chr_oshirase_b::hira_n
	.byte	chr_oshirase_b::hira_na
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_4
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::hira_na
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_ni
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_nu
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_ne
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_no
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_a_sm
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_i_sm
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_u_sm
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_e_sm
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_o_sm
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::kata_ru_b
	.byte	chr_oshirase_b::kata_i
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kata_ji
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_26+PPU_BG_COL_4
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::hira_ha
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_hi
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_fu
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_he
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_ho
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_ya_sm
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_yu_sm
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_yo_sm
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_tsu_sm
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_se
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::hira_fu
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_28
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::dakuten_lo
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_0+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_oshirase_b::blank_00

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_1+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_oshirase_b::blank_00

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_28+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_oshirase_b::blank_00

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_29+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_oshirase_b::blank_00

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_2+PPU_BG_COL_0
	.byte	NMI_INC_ROW|NMI_REPEAT|26, chr_oshirase_b::blank_00

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_2+PPU_BG_COL_1
	.byte	NMI_INC_ROW|NMI_REPEAT|26, chr_oshirase_b::blank_00

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_2+PPU_BG_COL_2
	.byte	NMI_INC_ROW|NMI_REPEAT|26, chr_oshirase_b::cursor

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_2+PPU_BG_COL_30
	.byte	NMI_INC_ROW|NMI_REPEAT|26, chr_oshirase_b::blank_00

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_2+PPU_BG_COL_31
	.byte	NMI_INC_ROW|NMI_REPEAT|26, chr_oshirase_b::blank_00

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_4
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::kata_ma
	.byte	chr_oshirase_b::kata_ri
	.byte	chr_oshirase_b::kata_o
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$2
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$A
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_1)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$19
	.byte	NMI_REPEAT|6, ((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$1F
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	:

	.byte	NMI_LIST_END_FDS
