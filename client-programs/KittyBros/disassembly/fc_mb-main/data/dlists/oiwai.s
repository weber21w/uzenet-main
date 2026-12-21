.include	"sys/ppu.i"

.include	"const.i"
.include	"chr_ext.i"
.include	"charmap.oiwai.i"

.linecont	+

.segment	"PRG_OIWAI_1_CODE"

; ----------------------------------------------------------------------
	.export	dlist_oiwai_victory
	.export	dlist_oiwai_name
	.export	dlist_oiwai_honorific
dlist_oiwai_victory:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::dialog_nw
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_5
	.byte	NMI_REPEAT|22, chr_oiwai::dialog_n

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::dialog_ne
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::dialog_w
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_5
	.byte	NMI_REPEAT|6, chr_oiwai::dialog_blank

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_11
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::dakuten_spec
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_12
	.byte	NMI_REPEAT|15, chr_oiwai::dialog_blank

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::dialog_e
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::dialog_w
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_5
	.byte	NMI_REPEAT|4, chr_oiwai::dialog_blank

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_9
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::hira_o_spec
	.byte	chr_oiwai::hira_me_spec
	.byte	chr_oiwai::hira_te_spec
	.byte	chr_oiwai::hira_to_spec
	.byte	chr_oiwai::hira_u_spec
	.byte	chr_oiwai::dialog_blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_15
	.byte	(:++)-(:+)
dlist_oiwai_name:
	: .byte	chr_oiwai::dialog_blank
	.byte	chr_oiwai::dialog_blank
	.byte	chr_oiwai::dialog_blank
	.byte	chr_oiwai::dialog_blank
	.byte	chr_oiwai::dialog_blank
dlist_oiwai_honorific:
	.byte	chr_oiwai::dialog_blank
	.byte	chr_oiwai::dialog_blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_22
	.byte	NMI_REPEAT|5, chr_oiwai::dialog_blank

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::dialog_e
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::dialog_w
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_5
	.byte	NMI_REPEAT|22, chr_oiwai::dialog_blank

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::dialog_e
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::dialog_w
	.byte	chr_oiwai::dialog_blank
	.byte	chr_oiwai::dialog_blank
	.byte	'1'
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_8
	.byte	NMI_REPEAT|5, '0'

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_13
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::hira_te
	.byte	chr_oiwai::hira_n
	.byte	chr_oiwai::dialog_blank
	.byte	chr_oiwai::hira_ku
	.byte	chr_oiwai::hira_ri
	.byte	chr_oiwai::hira_a
	.byte	chr_oiwai::hira_shi
	.byte	chr_oiwai::hira_ma
	.byte	chr_oiwai::hira_shi
	.byte	chr_oiwai::hira_ta
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_23
	.byte	NMI_REPEAT|4, chr_oiwai::dialog_blank

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::dialog_e
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::dialog_w
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_5
	.byte	NMI_REPEAT|13, chr_oiwai::dialog_blank

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_18
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::dialog_blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_19
	.byte	NMI_REPEAT|8, chr_oiwai::dialog_blank

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::dialog_e
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::dialog_w
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_5
	.byte	NMI_REPEAT|22, chr_oiwai::dialog_blank

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::dialog_e
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::dialog_sw
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_5
	.byte	NMI_REPEAT|22, chr_oiwai::dialog_s

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::dialog_se
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	.byte	chr_oiwai::border+2
	.byte	chr_oiwai::border+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	.byte	chr_oiwai::border+4
	.byte	chr_oiwai::border+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_26+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_27+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_28+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_29+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	.byte	chr_oiwai::border+1
	.byte	chr_oiwai::border+0
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$0
	.byte	NMI_REPEAT|8, PPU_BG_COLOR_LINE_2_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$8
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_2)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$9
	.byte	NMI_REPEAT|6, ((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$F
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_2)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$17
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_2)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$19
	.byte	NMI_REPEAT|6, ((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$1F
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_1)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$20
	.byte	NMI_REPEAT|24, PPU_BG_COLOR_LINE_2_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$38
	.byte	NMI_REPEAT|8, ((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
	.export	dlist_oiwai_code
dlist_oiwai_code:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_11
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::dakuten_spec
	.byte	chr_oiwai::dialog_blank
	.byte	chr_oiwai::dialog_blank
	.byte	chr_oiwai::dialog_blank
	.byte	chr_oiwai::dakuten_spec
	:

	.export	dlist_oiwai_postcard_msg
dlist_oiwai_postcard_msg:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_7
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::hira_ko
	.byte	chr_oiwai::hira_no
	.byte	chr_oiwai::hira_a_spec
	.byte	chr_oiwai::hira_n_spec
	.byte	chr_oiwai::hira_ko_spec
	.byte	chr_oiwai::hira_u_spec_b
	.byte	chr_oiwai::hira_wo
	.byte	chr_oiwai::hira_ha_spec
	.byte	chr_oiwai::hira_ka_spec
	.byte	chr_oiwai::hira_ki_spec
	.byte	chr_oiwai::hira_ni
	.byte	chr_oiwai::hira_ka
	.byte	chr_oiwai::hira_i
	.byte	chr_oiwai::hira_te
	.byte	chr_oiwai::hira_o
	.byte	chr_oiwai::hira_ku
	.byte	chr_oiwai::hira_tsu_sm
	.byte	chr_oiwai::hira_te
	.byte	chr_oiwai::hira_ne
	:

	.export	dlist_oiwai_code_value_line
dlist_oiwai_code_value_line:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_13
	.byte	dlist_oiwai_code_value_end-dlist_oiwai_code_value

	.export	dlist_oiwai_code_value
dlist_oiwai_code_value:
	.byte	chr_oiwai::dialog_blank
	.byte	chr_oiwai::dialog_blank
	.byte	chr_oiwai::dialog_blank
	.byte	chr_oiwai::dialog_blank
	.byte	chr_oiwai::dialog_blank
	.byte	chr_oiwai::dialog_blank
dlist_oiwai_code_value_end:

	.export	dlist_oiwai_details_msg
dlist_oiwai_details_msg:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_7
	.byte	(:++)-(:+)
	: .byte	chr_oiwai::hira_ku
	.byte	chr_oiwai::hira_wa
	.byte	chr_oiwai::hira_shi
	.byte	chr_oiwai::hira_ku
	.byte	chr_oiwai::hira_ha
	.byte	chr_oiwai::hira_o
	.byte	chr_oiwai::hira_shi
	.byte	chr_oiwai::hira_ra
	.byte	chr_oiwai::hira_se
	.byte	chr_oiwai::hira_wo
	.byte	chr_oiwai::hira_mi
	.byte	chr_oiwai::hira_te
	.byte	chr_oiwai::hira_ne
	:

	.byte	NMI_LIST_END_FDS
; ----------------
	.assert	((dlist_oiwai_code_value_end-dlist_oiwai_code_value)=(game_oiwai_code_buffer_end-game_oiwai_code_buffer))\
	,error\
	,"dlist_oiwai_code_value mis-sized"
