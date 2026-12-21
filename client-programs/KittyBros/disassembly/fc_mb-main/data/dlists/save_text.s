.include	"sys/ppu.i"

.include	"const.i"
.include	"chr_ext.i"
.include	"charmap.slot.i"

.segment	"PRG_SLOT_CODE"

        .export dlist_slot_menu
dlist_slot_menu:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+65
	.byte	chr_slot_bg::scenery+66
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_22
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+68
	.byte	chr_slot_bg::scenery+69
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_10
	.byte	NMI_REPEAT|12, chr_slot_bg::scenery+67

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_10
	.byte	NMI_REPEAT|12, chr_slot_bg::scenery+83

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_8
	.byte	NMI_INC_ROW|NMI_REPEAT|5, chr_slot_bg::scenery+88

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_23
	.byte	NMI_INC_ROW|NMI_REPEAT|5, chr_slot_bg::scenery+89

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+86
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_9
	.byte	NMI_REPEAT|6, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_23
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+87
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_15
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::dakuten_lo
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_16
	.byte	NMI_REPEAT|7, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_9
	.byte	(:++)-(:+)
	: .byte	"  "
	.byte	chr_slot_bg::hira_mo
	.byte	chr_slot_bg::hira_u
	.byte	chr_slot_bg::hira_i
	.byte	chr_slot_bg::hira_chi
	.byte	chr_slot_bg::hira_to
	.byte	' '
	.byte	chr_slot_bg::kata_chi
	.byte	chr_slot_bg::kata_ya_sm
	.byte	chr_slot_bg::kata_re
	.byte	chr_slot_bg::kata_n
	.byte	chr_slot_bg::kata_ji
	.byte	' '
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_9
	.byte	NMI_REPEAT|9, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_18
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::dakuten_lo
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_19
	.byte	NMI_REPEAT|4, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_9
	.byte	(:++)-(:+)
	: .byte	"  "
	.byte	chr_slot_bg::kata_ta
	.byte	chr_slot_bg::kata_i
	.byte	chr_slot_bg::kata_to
	.byte	chr_slot_bg::kata_ru
	.byte	chr_slot_bg::hira_ni
	.byte	' '
	.byte	chr_slot_bg::hira_mo
	.byte	chr_slot_bg::hira_to
	.byte	chr_slot_bg::hira_ru
	.byte	"   "
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_9
	.byte	NMI_REPEAT|14, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_9
	.byte	(:++)-(:+)
	: .byte	"  "
	.byte	chr_slot_bg::kata_su
	.byte	chr_slot_bg::kata_ko
	.byte	chr_slot_bg::kata_a
	.byte	chr_slot_bg::hira_wo
	.byte	' '
	.byte	chr_slot_bg::hira_mi
	.byte	chr_slot_bg::hira_ru
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_18
	.byte	NMI_REPEAT|5, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+90
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_9
	.byte	NMI_REPEAT|14, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_23
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+91
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+81
	.byte	chr_slot_bg::scenery+82
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_10
	.byte	NMI_REPEAT|12, chr_slot_bg::scenery+83

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_22
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+84
	.byte	chr_slot_bg::scenery+85
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
        .export dlist_slot_top_5
dlist_slot_top_5:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_2+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+65
	.byte	chr_slot_bg::scenery+66
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_2+PPU_BG_COL_4
	.byte	NMI_REPEAT|24, chr_slot_bg::scenery+67

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_2+PPU_BG_COL_28
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+68
	.byte	chr_slot_bg::scenery+69
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+88
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_3
	.byte	NMI_REPEAT|6, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_9
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::top+8
	.byte	chr_slot_bg::top+9
	.byte	chr_slot_bg::top+10
	.byte	chr_slot_bg::top+11
	.byte	chr_slot_bg::top+12
	.byte	chr_slot_bg::top+13
	.byte	chr_slot_bg::top+14
	.byte	chr_slot_bg::top+15
	.byte	chr_slot_bg::five_b+0
	.byte	"  "
	.byte	chr_slot_bg::five_b+3
	.byte	chr_slot_bg::five_b+4
	.byte	chr_slot_bg::five_b+5
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_23
	.byte	NMI_REPEAT|6, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+87
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+88
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_3
	.byte	NMI_REPEAT|6, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_9
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::top+0
	.byte	chr_slot_bg::top+1
	.byte	chr_slot_bg::top+2
	.byte	chr_slot_bg::top+3
	.byte	chr_slot_bg::top+4
	.byte	chr_slot_bg::top+5
	.byte	chr_slot_bg::top+6
	.byte	chr_slot_bg::top+7
	.byte	chr_slot_bg::five_b+1
	.byte	"  "
	.byte	chr_slot_bg::five_a+0
	.byte	chr_slot_bg::five_a+1
	.byte	chr_slot_bg::five_b+6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_23
	.byte	NMI_REPEAT|6, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+89
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+88
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_3
	.byte	NMI_REPEAT|6, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_9
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::top+16
	.byte	chr_slot_bg::top+17
	.byte	chr_slot_bg::top+18
	.byte	chr_slot_bg::top+19
	.byte	chr_slot_bg::top+20
	.byte	chr_slot_bg::top+21
	.byte	chr_slot_bg::top+22
	.byte	chr_slot_bg::top+23
	.byte	chr_slot_bg::five_b+2
	.byte	"  "
	.byte	chr_slot_bg::five_b+8
	.byte	chr_slot_bg::five_b+9
	.byte	chr_slot_bg::five_b+7
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_23
	.byte	NMI_REPEAT|6, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+89
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+105
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_3
	.byte	NMI_REPEAT|5, chr_slot_bg::scenery+106

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+109
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_9
	.byte	NMI_REPEAT|9, chr_slot_bg::scenery+106

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_18
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+109
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_19
	.byte	NMI_REPEAT|10, chr_slot_bg::scenery+106

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+107
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+88
	.byte	"  1  "
	.byte	chr_slot_bg::scenery+103
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_9
	.byte	NMI_REPEAT|9, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_18
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+103
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_19
	.byte	NMI_REPEAT|10, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+89
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+105
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_3
	.byte	NMI_REPEAT|5, chr_slot_bg::scenery+106

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+108
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_9
	.byte	NMI_REPEAT|9, chr_slot_bg::scenery+106

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_18
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+108
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_19
	.byte	NMI_REPEAT|10, chr_slot_bg::scenery+106

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+107
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+88
	.byte	"  2  "
	.byte	chr_slot_bg::scenery+103
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_9
	.byte	NMI_REPEAT|9, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_18
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+103
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_19
	.byte	NMI_REPEAT|10, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+89
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+105
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_3
	.byte	NMI_REPEAT|5, chr_slot_bg::scenery+106

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+108
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_9
	.byte	NMI_REPEAT|9, chr_slot_bg::scenery+106

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_18
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+108
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_19
	.byte	NMI_REPEAT|10, chr_slot_bg::scenery+106

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+107
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+88
	.byte	"  3  "
	.byte	chr_slot_bg::scenery+103
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_9
	.byte	NMI_REPEAT|9, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_18
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+103
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_19
	.byte	NMI_REPEAT|10, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+89
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+105
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_3
	.byte	NMI_REPEAT|5, chr_slot_bg::scenery+106

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+108
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_9
	.byte	NMI_REPEAT|9, chr_slot_bg::scenery+106

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_18
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+108
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_19
	.byte	NMI_REPEAT|10, chr_slot_bg::scenery+106

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+107
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+88
	.byte	"  4  "
	.byte	chr_slot_bg::scenery+103
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_9
	.byte	NMI_REPEAT|9, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_18
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+103
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_19
	.byte	NMI_REPEAT|10, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+89
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+105
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_3
	.byte	NMI_REPEAT|5, chr_slot_bg::scenery+106

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+108
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_9
	.byte	NMI_REPEAT|9, chr_slot_bg::scenery+106

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_18
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+108
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_19
	.byte	NMI_REPEAT|10, chr_slot_bg::scenery+106

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+107
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+90
	.byte	"  5  "
	.byte	chr_slot_bg::scenery+103
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_9
	.byte	NMI_REPEAT|9, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_18
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+103
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_19
	.byte	NMI_REPEAT|10, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+89
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+81
	.byte	chr_slot_bg::scenery+82
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_4
	.byte	NMI_REPEAT|4, chr_slot_bg::scenery+83

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+104
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_9
	.byte	NMI_REPEAT|9, chr_slot_bg::scenery+83

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_18
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+104
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_19
	.byte	NMI_REPEAT|9, chr_slot_bg::scenery+83

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_28
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+84
	.byte	chr_slot_bg::scenery+85
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+65
	.byte	chr_slot_bg::scenery+66
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_4
	.byte	NMI_REPEAT|24, chr_slot_bg::scenery+67

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_28
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+68
	.byte	chr_slot_bg::scenery+69
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+88
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_3
	.byte	(:++)-(:+)
	: .byte	' '
	:

        .export dlist_slot_top_5_name, dlist_slot_top_5_name_end
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_4
	.byte	(:+)-dlist_slot_top_5_name
dlist_slot_top_5_name:	.byte	"     "
dlist_slot_top_5_name_end:
	:

        .export dlist_slot_top_5_honorific
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_9
	.byte	(:+)-dlist_slot_top_5_honorific
dlist_slot_top_5_honorific:	.byte	' '
	.byte	chr_slot_bg::hira_n
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_11
	.byte	(:++)-(:+)
	: .byte	' '
	.byte	chr_slot_bg::hira_no
	.byte	' '
	.byte	chr_slot_bg::hira_to
	.byte	chr_slot_bg::hira_ku
	.byte	chr_slot_bg::hira_te
	.byte	chr_slot_bg::hira_n
	.byte	' '
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_18
	.byte	NMI_REPEAT|11, ' '

        .export dlist_slot_top_5_score, dlist_slot_top_5_score_end
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_19
	.byte	(:+)-dlist_slot_top_5_score
dlist_slot_top_5_score:	.byte	"      "
dlist_slot_top_5_score_end:
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+89
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+105
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, chr_slot_bg::scenery+106

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+107
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+88
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+89
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+88
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+89
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+88
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+89
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+88
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_3
	.byte	NMI_REPEAT|26, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+89
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+81
	.byte	chr_slot_bg::scenery+82
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_4
	.byte	NMI_REPEAT|24, chr_slot_bg::scenery+83

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_28
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+84
	.byte	chr_slot_bg::scenery+85
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+chr_slot_bg::hira_ke
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_2)
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
        .export dlist_slot_save_req
dlist_slot_save_req:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::dakuten_lo
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::hira_se
	.byte	chr_slot_bg::kana_dash
	.byte	chr_slot_bg::hira_fu
	.byte	chr_slot_bg::hira_shi
	.byte	chr_slot_bg::hira_ma
	.byte	chr_slot_bg::hira_su
	.byte	chr_slot_bg::hira_ka
	.byte	'?'
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_19
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::hira_su
	.byte	chr_slot_bg::hira_ru
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_19
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::hira_shi
	.byte	chr_slot_bg::hira_na
	.byte	chr_slot_bg::hira_i
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
        .export dlist_slot_press_a
dlist_slot_press_a:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_11
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::dakuten_lo
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_19
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::dakuten_lo
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_10
	.byte	(:++)-(:+)
	: .byte	'A'
	.byte	chr_slot_bg::hira_ho
	.byte	chr_slot_bg::hira_ta
	.byte	chr_slot_bg::hira_n
	.byte	chr_slot_bg::hira_wo
	.byte	chr_slot_bg::hira_o
	.byte	chr_slot_bg::hira_shi
	.byte	chr_slot_bg::hira_te
	.byte	chr_slot_bg::hira_ku
	.byte	chr_slot_bg::hira_ta
	.byte	chr_slot_bg::hira_sa
	.byte	chr_slot_bg::hira_i
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
        .export dlist_slot_saving
dlist_slot_saving:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_14
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::dakuten_lo
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::dakuten_lo
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::hira_se
	.byte	chr_slot_bg::kana_dash
	.byte	chr_slot_bg::hira_fu
	.byte	chr_slot_bg::hira_chi
	.byte	chr_slot_bg::hira_yu_sm
	.byte	chr_slot_bg::hira_u
	.byte	chr_slot_bg::hira_te
	.byte	chr_slot_bg::hira_su
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
        .export dlist_slot_flip_disk
dlist_slot_flip_disk:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_20
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::dakuten_lo
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_10
	.byte	(:++)-(:+)
	: .byte	'A'
	.byte	chr_slot_bg::hira_me
	.byte	chr_slot_bg::hira_n
	.byte	chr_slot_bg::hira_wo
	.byte	chr_slot_bg::hira_se
	.byte	chr_slot_bg::hira_tsu_sm
	.byte	chr_slot_bg::hira_to
	.byte	chr_slot_bg::hira_shi
	.byte	chr_slot_bg::hira_te
	.byte	chr_slot_bg::hira_ku
	.byte	chr_slot_bg::hira_ta
	.byte	chr_slot_bg::hira_sa
	.byte	chr_slot_bg::hira_i
	:

	.byte	NMI_LIST_END_FDS
