.include	"sys/ppu.i"

.include	"const.i"
.include	"chr_ext.i"
.include	"charmap.owari.i"

.segment	"PRG_OWARI_2_CODE"


; ----------------------------------------------------------------------
	.export	dlist_owari
	.export	dlist_owari_name
	.export	dlist_owari_honorific
dlist_owari:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_0+PPU_BG_COL_4
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+0
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_0+PPU_BG_COL_9
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_0+PPU_BG_COL_18
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+2
	.byte	chr_owari::blank
	.byte	chr_owari::blank
	.byte	chr_owari::dot+0
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_1+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_owari::blank
	.byte	chr_owari::dot+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_1+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+2
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_1+PPU_BG_COL_14
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_1+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+2
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_1+PPU_BG_COL_30
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+0
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_2+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+1
	.byte	chr_owari::blank
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::dialog_nw
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_5
	.byte	NMI_REPEAT|22, chr_owari::dialog_n

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_owari::dialog_ne
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::dialog_w
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_5
	.byte	NMI_REPEAT|4, chr_owari::dialog_blank

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_9
	.byte	(:++)-(:+)
	: .byte	chr_owari::msg_a+0
	.byte	chr_owari::msg_a+1
	.byte	chr_owari::msg_a+2
	.byte	chr_owari::msg_a+3
	.byte	chr_owari::msg_a+4
	.byte	chr_owari::msg_a+5
	.byte	chr_owari::msg_a+6
	.byte	chr_owari::msg_a+7
	.byte	chr_owari::msg_a+8
	.byte	chr_owari::msg_a+9
	.byte	chr_owari::msg_a+10
	.byte	chr_owari::msg_a+11
	.byte	chr_owari::msg_a+12
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_22
	.byte	NMI_REPEAT|5, chr_owari::dialog_blank

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_owari::dialog_e
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::dialog_w
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_5
	.byte	NMI_REPEAT|4, chr_owari::dialog_blank

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_9
	.byte	(:++)-(:+)
	: .byte	chr_owari::msg_b+0
	.byte	chr_owari::msg_b+1
	.byte	chr_owari::msg_b+2
	.byte	chr_owari::msg_b+3
	.byte	chr_owari::msg_b+4
	.byte	chr_owari::msg_b+5
	.byte	chr_owari::msg_b+6
	.byte	chr_owari::msg_b+7
	.byte	chr_owari::msg_b+8
	.byte	chr_owari::msg_b+9
	.byte	chr_owari::msg_b+10
	.byte	chr_owari::msg_b+11
	.byte	chr_owari::msg_b+12
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_22
	.byte	NMI_REPEAT|5, chr_owari::dialog_blank

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_owari::dialog_e
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::dot+2
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_owari::blank
	.byte	chr_owari::blank
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::dialog_w
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_5
	.byte	NMI_REPEAT|4, chr_owari::dialog_blank

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_9
	.byte	(:++)-(:+)
	: .byte	chr_owari::msg_c+0
	.byte	chr_owari::msg_c+1
	.byte	chr_owari::msg_c+2
	.byte	chr_owari::msg_c+3
	.byte	chr_owari::msg_c+4
	.byte	chr_owari::msg_c+5
	.byte	chr_owari::msg_c+6
	.byte	chr_owari::msg_c+7
	.byte	chr_owari::msg_c+8
	.byte	chr_owari::msg_c+9
	.byte	chr_owari::msg_c+10
	.byte	chr_owari::msg_c+11
	.byte	chr_owari::msg_c+12
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_22
	.byte	NMI_REPEAT|5, chr_owari::dialog_blank

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_owari::dialog_e
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_1
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+0
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::dialog_w
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_5
	.byte	NMI_REPEAT|4, chr_owari::dialog_blank

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_9
	.byte	(:++)-(:+)
dlist_owari_name:
	: .byte	chr_owari::dialog_blank
	.byte	chr_owari::dialog_blank
	.byte	chr_owari::dialog_blank
	.byte	chr_owari::dialog_blank
	.byte	chr_owari::dialog_blank
dlist_owari_honorific:
	.byte	chr_owari::dialog_blank
	.byte	chr_owari::dialog_blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_16
	.byte	NMI_REPEAT|11, chr_owari::dialog_blank

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_owari::dialog_e
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::dialog_w
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_5
	.byte	NMI_REPEAT|22, chr_owari::dialog_blank

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_owari::dialog_e
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::dialog_w
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_5
	.byte	NMI_REPEAT|4, chr_owari::dialog_blank

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_9
	.byte	(:++)-(:+)
	: .byte	'2'
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_10
	.byte	NMI_REPEAT|5, '0'

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_15
	.byte	(:++)-(:+)
	: .byte	chr_owari::hira_te
	.byte	chr_owari::hira_n
	.byte	chr_owari::dialog_blank
	.byte	chr_owari::hira_ku
	.byte	chr_owari::hira_ri
	.byte	chr_owari::hira_a
	.byte	chr_owari::hira_shi
	.byte	chr_owari::hira_ma
	.byte	chr_owari::hira_shi
	.byte	chr_owari::hira_ta
	.byte	chr_owari::dialog_blank
	.byte	chr_owari::dialog_blank
	.byte	chr_owari::dialog_e
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::dialog_sw
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_5
	.byte	NMI_REPEAT|22, chr_owari::dialog_s

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_owari::dialog_se
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::border+2
	.byte	chr_owari::border+3
	.byte	chr_owari::dot+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	.byte	chr_owari::border+4
	.byte	chr_owari::border+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+2
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_24
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+0
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_13
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_4
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+2
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_9
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+0
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+1
	.byte	chr_owari::blank
	.byte	chr_owari::blank
	.byte	chr_owari::line_v
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_15
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+2
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_20
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+0
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_30
	.byte	(:++)-(:+)
	: .byte	chr_owari::ellipse+3
	.byte	chr_owari::block_d+14
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_d+8
	.byte	chr_owari::block_d+9
	.byte	chr_owari::block_d+10
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_5
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_12
	.byte	NMI_REPEAT|8, chr_owari::block_d+4

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_a+3
	.byte	chr_owari::block_a+2
	.byte	chr_owari::block_a+4
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_1
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+2
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_a+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_13
	.byte	NMI_REPEAT|6, chr_owari::block_a+2

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_19
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_a+4
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_26
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+0
	.byte	chr_owari::blank
	.byte	chr_owari::blank
	.byte	chr_owari::block_a+3
	.byte	chr_owari::block_a+2
	.byte	chr_owari::block_a+4
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_d+4
	.byte	chr_owari::block_d+4
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_owari::dot+1
	.byte	chr_owari::blank
	.byte	chr_owari::blank
	.byte	chr_owari::blank
	.byte	chr_owari::block_a+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_13
	.byte	NMI_REPEAT|6, chr_owari::block_a+2

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_19
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_a+4
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_a+3
	.byte	chr_owari::block_a+2
	.byte	chr_owari::block_a+4
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_c
	.byte	chr_owari::block_c
	.byte	chr_owari::block_d+6
	.byte	chr_owari::block_d+6
	.byte	chr_owari::unk
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_a+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_13
	.byte	NMI_REPEAT|6, chr_owari::block_a+2

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_19
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_a+4
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_a+3
	.byte	chr_owari::block_a+2
	.byte	chr_owari::block_a+4
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_c
	.byte	chr_owari::block_b
	.byte	chr_owari::block_c
	.byte	chr_owari::block_c
	.byte	chr_owari::block_c
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_8
	.byte	NMI_REPEAT|4, chr_owari::block_d+4

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_a+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_13
	.byte	NMI_REPEAT|6, chr_owari::block_a+2

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_19
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_a+4
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_20
	.byte	NMI_REPEAT|4, chr_owari::block_d+4

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_a+3
	.byte	chr_owari::block_a+2
	.byte	chr_owari::block_a+4
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_c
	.byte	chr_owari::block_b
	.byte	chr_owari::block_a+2
	.byte	chr_owari::block_a+2
	.byte	chr_owari::block_a+4
	.byte	chr_owari::block_d+4
	.byte	chr_owari::block_d+4
	.byte	chr_owari::block_d+4
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_8
	.byte	NMI_REPEAT|4, chr_owari::block_d+7

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_a+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_13
	.byte	NMI_REPEAT|6, chr_owari::block_a+2

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_19
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_a+4
	.byte	chr_owari::ellipse+0
	.byte	chr_owari::ellipse+1
	.byte	chr_owari::ellipse+2
	.byte	chr_owari::block_d+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_a+3
	.byte	chr_owari::block_a+2
	.byte	chr_owari::block_a+4
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_26+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_c
	.byte	chr_owari::block_b
	.byte	chr_owari::block_a+2
	.byte	chr_owari::block_a+2
	.byte	chr_owari::block_a+4
	.byte	chr_owari::block_d+0
	.byte	chr_owari::block_d+0
	.byte	chr_owari::block_d+0
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_26+PPU_BG_COL_8
	.byte	NMI_REPEAT|4, chr_owari::block_d+7

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_26+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_a+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_26+PPU_BG_COL_13
	.byte	NMI_REPEAT|4, chr_owari::block_a+2

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_26+PPU_BG_COL_17
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_d+12
	.byte	chr_owari::block_d+11
	.byte	chr_owari::block_a+0
	.byte	chr_owari::ellipse+0
	.byte	chr_owari::ellipse+1
	.byte	chr_owari::ellipse+2
	.byte	chr_owari::block_d+5
	.byte	chr_owari::block_c
	.byte	chr_owari::block_c
	.byte	chr_owari::block_c
	.byte	chr_owari::blank
	.byte	chr_owari::blank
	.byte	chr_owari::block_a+3
	.byte	chr_owari::block_a+2
	.byte	chr_owari::block_a+4
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_27+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_c
	.byte	chr_owari::block_b
	.byte	chr_owari::block_a+2
	.byte	chr_owari::block_a+2
	.byte	chr_owari::block_a+4
	.byte	chr_owari::block_d+1
	.byte	chr_owari::block_d+1
	.byte	chr_owari::block_d+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_27+PPU_BG_COL_8
	.byte	NMI_REPEAT|4, chr_owari::block_d+7

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_27+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_a+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_27+PPU_BG_COL_13
	.byte	NMI_REPEAT|4, chr_owari::block_a+2

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_27+PPU_BG_COL_17
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_a+4
	.byte	chr_owari::block_d+7
	.byte	chr_owari::block_d+7
	.byte	chr_owari::ellipse+0
	.byte	chr_owari::ellipse+1
	.byte	chr_owari::ellipse+2
	.byte	chr_owari::block_d+5
	.byte	chr_owari::block_c
	.byte	chr_owari::block_c
	.byte	chr_owari::block_c
	.byte	chr_owari::blank
	.byte	chr_owari::blank
	.byte	chr_owari::block_a+3
	.byte	chr_owari::block_a+2
	.byte	chr_owari::block_a+4
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_28+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_c
	.byte	chr_owari::block_b
	.byte	chr_owari::block_a+2
	.byte	chr_owari::block_a+2
	.byte	chr_owari::block_a+4
	.byte	chr_owari::block_d+2
	.byte	chr_owari::block_d+2
	.byte	chr_owari::block_d+2
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_28+PPU_BG_COL_8
	.byte	NMI_REPEAT|4, chr_owari::block_d+7

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_28+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_a+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_28+PPU_BG_COL_13
	.byte	NMI_REPEAT|4, chr_owari::block_a+2

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_28+PPU_BG_COL_17
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_a+4
	.byte	chr_owari::block_d+7
	.byte	chr_owari::block_d+7
	.byte	chr_owari::ellipse+0
	.byte	chr_owari::ellipse+1
	.byte	chr_owari::ellipse+2
	.byte	chr_owari::block_d+5
	.byte	chr_owari::block_c
	.byte	chr_owari::block_c
	.byte	chr_owari::block_c
	.byte	chr_owari::block_d+4
	.byte	chr_owari::block_d+4
	.byte	chr_owari::block_d+3
	.byte	chr_owari::block_a+2
	.byte	chr_owari::block_a+4
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_29+PPU_BG_COL_0
	.byte	NMI_REPEAT|7, chr_owari::ellipse+3

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_29+PPU_BG_COL_7
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_d+0
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_29+PPU_BG_COL_8
	.byte	NMI_REPEAT|4, chr_owari::block_d+7

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_29+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_d+3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_29+PPU_BG_COL_13
	.byte	NMI_REPEAT|4, chr_owari::block_d+11

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_29+PPU_BG_COL_17
	.byte	(:++)-(:+)
	: .byte	chr_owari::block_a
	.byte	chr_owari::block_d+7
	.byte	chr_owari::block_d+7
	.byte	chr_owari::ellipse+0
	.byte	chr_owari::ellipse+1
	.byte	chr_owari::ellipse+2
	.byte	chr_owari::block_d+5
	.byte	chr_owari::block_c
	.byte	chr_owari::block_c
	.byte	chr_owari::block_c
	.byte	chr_owari::block_d+0
	.byte	chr_owari::block_d+0
	.byte	chr_owari::block_d+0
	.byte	chr_owari::block_a+2
	.byte	chr_owari::block_a+4
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$0
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_3)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_3)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_3)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_3)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_3)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$9
	.byte	NMI_REPEAT|6, PPU_BG_COLOR_LINE_0_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$F
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_3)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_1)
	.byte	NMI_REPEAT|6, PPU_BG_COLOR_LINE_0_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$17
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_1)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$20
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_3)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_3)
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_3)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_3)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_0)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$2F
	.byte	NMI_REPEAT|7, PPU_BG_COLOR_LINE_2_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$36
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$38
	.byte	NMI_REPEAT|8, ((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)

	.byte	NMI_LIST_END_FDS
