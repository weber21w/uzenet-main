.include	"sys/ppu.i"

.include	"const.i"
.include	"chr_ext.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
	.export	dlist_name_attr_a
dlist_name_attr_a:
	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$20
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	:

	.byte	NMI_LIST_END_FDS
; ----------------
	.export	dlist_name_attr_b
dlist_name_attr_b:
	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$20
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	:

	.byte	NMI_LIST_END_FDS
; ----------------
	.export	dlist_name_attr_c
dlist_name_attr_c:
	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$20
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	:

	.byte	NMI_LIST_END_FDS
; ----------------
	.export	dlist_name_otoko
dlist_name_otoko:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_15
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::hira_o
	.byte	chr_oshirase_b::hira_to
	.byte	chr_oshirase_b::hira_ko
	:

	.byte	NMI_LIST_END_FDS
; ----------------
	.export	dlist_name_onna
dlist_name_onna:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_15
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::hira_o
	.byte	chr_oshirase_b::hira_n
	.byte	chr_oshirase_b::hira_na
	:

	.byte	NMI_LIST_END_FDS
; ----------------
	.export	dlist_name_player_0_1
dlist_name_player_0_1:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_4
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::kata_ma
	.byte	chr_oshirase_b::kata_ri
	.byte	chr_oshirase_b::kata_o
	.byte	chr_oshirase_b::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_26
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::kata_ru_b
	.byte	chr_oshirase_b::kata_i
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kata_ji
	:

	.byte	NMI_LIST_END_FDS
; ----------------
	.export	dlist_name_player_1_0
dlist_name_player_1_0:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_4
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::kata_ru_b
	.byte	chr_oshirase_b::kata_i
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kata_ji
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_26
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::kata_ma
	.byte	chr_oshirase_b::kata_ri
	.byte	chr_oshirase_b::kata_o
	.byte	chr_oshirase_b::blank
	:

	.byte	NMI_LIST_END_FDS
; ----------------
	.export	dlist_name_screen_null
dlist_name_screen_null:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_15
	.byte	(:++)-(:+)
	.export	LAE6D
LAE6D:
	: .byte	chr_oshirase_b::hira_a
	.byte	chr_oshirase_b::hira_a
	.byte	chr_oshirase_b::hira_a
	.byte	chr_oshirase_b::hira_a
	.byte	chr_oshirase_b::hira_a
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_15
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::hira_a
	.byte	chr_oshirase_b::hira_a
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_15
	.byte	(:++)-(:+)
	: .byte	chr_oshirase_b::hira_a
	.byte	chr_oshirase_b::hira_a
	.byte	chr_oshirase_b::hira_a
	:

	.byte	NMI_LIST_END_FDS
