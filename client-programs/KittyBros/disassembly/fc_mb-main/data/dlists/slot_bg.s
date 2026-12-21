.include	"sys/ppu.i"

.include	"const.i"
.include	"charmap.slot.i"
.include	"chr_ext.i"

.segment	"PRG_SLOT_CODE"

        .export dlist_slot_bg
dlist_slot_bg:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+65
	.byte	chr_slot_bg::scenery+66
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_8
	.byte	NMI_REPEAT|16, chr_slot_bg::scenery+67

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_24
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+68
	.byte	chr_slot_bg::scenery+69
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+86
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_7
	.byte	NMI_REPEAT|18, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+87
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_9
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::dakuten_lo
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+88
	.byte	" A"
	.byte	chr_slot_bg::hira_ho
	.byte	chr_slot_bg::hira_ta
	.byte	chr_slot_bg::hira_n
	.byte	chr_slot_bg::hira_wo
	.byte	" 3"
	.byte	chr_slot_bg::hira_ka
	.byte	chr_slot_bg::hira_i
	.byte	chr_slot_bg::hira_o
	.byte	chr_slot_bg::hira_shi
	.byte	chr_slot_bg::hira_te
	.byte	"     "
	.byte	chr_slot_bg::scenery+89
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+88
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_7
	.byte	NMI_REPEAT|18, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+89
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_17
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::dakuten_lo
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+88
	.byte	' '
	.byte	chr_slot_bg::hira_su
	.byte	chr_slot_bg::hira_ro
	.byte	chr_slot_bg::hira_tsu_sm
	.byte	chr_slot_bg::hira_to
	.byte	chr_slot_bg::hira_wo
	.byte	chr_slot_bg::hira_to
	.byte	chr_slot_bg::hira_me
	.byte	chr_slot_bg::hira_te
	.byte	chr_slot_bg::hira_ku
	.byte	chr_slot_bg::hira_ta
	.byte	chr_slot_bg::hira_sa
	.byte	chr_slot_bg::hira_i
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_20
	.byte	NMI_REPEAT|5, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+89
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+88
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_7
	.byte	NMI_REPEAT|18, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+89
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+90
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_7
	.byte	NMI_REPEAT|18, ' '

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+91
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_5
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+38
	.byte	chr_slot_bg::scenery+81
	.byte	chr_slot_bg::scenery+82
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_8
	.byte	NMI_REPEAT|16, chr_slot_bg::scenery+83

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_24
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+84
	.byte	chr_slot_bg::scenery+85
	.byte	chr_slot_bg::scenery+45
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_5
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+54
	.byte	chr_slot_bg::scenery+55
	.byte	chr_slot_bg::scenery+56
	.byte	chr_slot_bg::scenery+57
	.byte	chr_slot_bg::scenery+58
	.byte	chr_slot_bg::scenery+59
	.byte	chr_slot_bg::scenery+60
	.byte	chr_slot_bg::scenery+62
	.byte	chr_slot_bg::scenery+55
	.byte	chr_slot_bg::scenery+56
	.byte	chr_slot_bg::scenery+57
	.byte	chr_slot_bg::scenery+58
	.byte	chr_slot_bg::scenery+59
	.byte	chr_slot_bg::scenery+60
	.byte	chr_slot_bg::scenery+62
	.byte	chr_slot_bg::scenery+55
	.byte	chr_slot_bg::scenery+56
	.byte	chr_slot_bg::scenery+57
	.byte	chr_slot_bg::scenery+58
	.byte	chr_slot_bg::scenery+59
	.byte	chr_slot_bg::scenery+60
	.byte	chr_slot_bg::scenery+61
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_5
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+70
	.byte	chr_slot_bg::scenery+71
	.byte	chr_slot_bg::scenery+72
	.byte	chr_slot_bg::scenery+73
	.byte	chr_slot_bg::scenery+74
	.byte	chr_slot_bg::scenery+75
	.byte	chr_slot_bg::scenery+76
	.byte	chr_slot_bg::scenery+78
	.byte	chr_slot_bg::scenery+71
	.byte	chr_slot_bg::scenery+72
	.byte	chr_slot_bg::scenery+73
	.byte	chr_slot_bg::scenery+74
	.byte	chr_slot_bg::scenery+75
	.byte	chr_slot_bg::scenery+76
	.byte	chr_slot_bg::scenery+78
	.byte	chr_slot_bg::scenery+71
	.byte	chr_slot_bg::scenery+72
	.byte	chr_slot_bg::scenery+73
	.byte	chr_slot_bg::scenery+74
	.byte	chr_slot_bg::scenery+75
	.byte	chr_slot_bg::scenery+76
	.byte	chr_slot_bg::scenery+77
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+23
	.byte	chr_slot_bg::scenery+8
	.byte	chr_slot_bg::scenery+8
	.byte	chr_slot_bg::scenery+25
	.byte	chr_slot_bg::scenery+26
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+23
	.byte	chr_slot_bg::scenery+8
	.byte	chr_slot_bg::scenery+8
	.byte	chr_slot_bg::scenery+25
	.byte	chr_slot_bg::scenery+26
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+23
	.byte	chr_slot_bg::scenery+8
	.byte	chr_slot_bg::scenery+8
	.byte	chr_slot_bg::scenery+25
	.byte	chr_slot_bg::scenery+26
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+11
	.byte	chr_slot_bg::scenery+12
	.byte	chr_slot_bg::scenery+13
	.byte	chr_slot_bg::scenery+14
	.byte	chr_slot_bg::scenery+26
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+11
	.byte	chr_slot_bg::scenery+12
	.byte	chr_slot_bg::scenery+13
	.byte	chr_slot_bg::scenery+14
	.byte	chr_slot_bg::scenery+26
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+11
	.byte	chr_slot_bg::scenery+12
	.byte	chr_slot_bg::scenery+13
	.byte	chr_slot_bg::scenery+14
	.byte	chr_slot_bg::scenery+26
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+6
	.byte	chr_slot_bg::scenery+27
	.byte	chr_slot_bg::scenery+28
	.byte	chr_slot_bg::scenery+29
	.byte	chr_slot_bg::scenery+30
	.byte	chr_slot_bg::scenery+10
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+6
	.byte	chr_slot_bg::scenery+27
	.byte	chr_slot_bg::scenery+28
	.byte	chr_slot_bg::scenery+29
	.byte	chr_slot_bg::scenery+30
	.byte	chr_slot_bg::scenery+10
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+6
	.byte	chr_slot_bg::scenery+27
	.byte	chr_slot_bg::scenery+28
	.byte	chr_slot_bg::scenery+29
	.byte	chr_slot_bg::scenery+30
	.byte	chr_slot_bg::scenery+10
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+15
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+17
	.byte	chr_slot_bg::scenery+26
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+15
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+17
	.byte	chr_slot_bg::scenery+26
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+15
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+17
	.byte	chr_slot_bg::scenery+26
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+6
	.byte	chr_slot_bg::scenery+15
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+17
	.byte	chr_slot_bg::scenery+10
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+6
	.byte	chr_slot_bg::scenery+15
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+17
	.byte	chr_slot_bg::scenery+10
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+6
	.byte	chr_slot_bg::scenery+15
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::blank
	.byte	chr_slot_bg::scenery+17
	.byte	chr_slot_bg::scenery+10
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+31
	.byte	chr_slot_bg::scenery+32
	.byte	chr_slot_bg::scenery+32
	.byte	chr_slot_bg::scenery+33
	.byte	chr_slot_bg::scenery+26
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+31
	.byte	chr_slot_bg::scenery+32
	.byte	chr_slot_bg::scenery+32
	.byte	chr_slot_bg::scenery+33
	.byte	chr_slot_bg::scenery+26
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+31
	.byte	chr_slot_bg::scenery+32
	.byte	chr_slot_bg::scenery+32
	.byte	chr_slot_bg::scenery+33
	.byte	chr_slot_bg::scenery+26
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+6
	.byte	chr_slot_bg::scenery+7
	.byte	chr_slot_bg::scenery+24
	.byte	chr_slot_bg::scenery+24
	.byte	chr_slot_bg::scenery+9
	.byte	chr_slot_bg::scenery+10
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+6
	.byte	chr_slot_bg::scenery+7
	.byte	chr_slot_bg::scenery+24
	.byte	chr_slot_bg::scenery+24
	.byte	chr_slot_bg::scenery+9
	.byte	chr_slot_bg::scenery+10
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+6
	.byte	chr_slot_bg::scenery+7
	.byte	chr_slot_bg::scenery+24
	.byte	chr_slot_bg::scenery+24
	.byte	chr_slot_bg::scenery+9
	.byte	chr_slot_bg::scenery+10
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+23
	.byte	chr_slot_bg::scenery+8
	.byte	chr_slot_bg::scenery+8
	.byte	chr_slot_bg::scenery+25
	.byte	chr_slot_bg::scenery+26
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+11
	.byte	chr_slot_bg::scenery+12
	.byte	chr_slot_bg::scenery+13
	.byte	chr_slot_bg::scenery+14
	.byte	chr_slot_bg::scenery+26
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+23
	.byte	chr_slot_bg::scenery+8
	.byte	chr_slot_bg::scenery+8
	.byte	chr_slot_bg::scenery+25
	.byte	chr_slot_bg::scenery+26
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+6
	.byte	chr_slot_bg::scenery+7
	.byte	chr_slot_bg::scenery+92
	.byte	chr_slot_bg::scenery+93
	.byte	chr_slot_bg::scenery+9
	.byte	chr_slot_bg::scenery+10
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+6
	.byte	chr_slot_bg::scenery+27
	.byte	chr_slot_bg::scenery+47
	.byte	chr_slot_bg::scenery+48
	.byte	chr_slot_bg::scenery+30
	.byte	chr_slot_bg::scenery+10
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+6
	.byte	chr_slot_bg::scenery+7
	.byte	chr_slot_bg::scenery+92
	.byte	chr_slot_bg::scenery+93
	.byte	chr_slot_bg::scenery+9
	.byte	chr_slot_bg::scenery+10
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+101
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+23
	.byte	chr_slot_bg::scenery+94
	.byte	chr_slot_bg::scenery+95
	.byte	chr_slot_bg::scenery+25
	.byte	chr_slot_bg::scenery+26
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+15
	.byte	chr_slot_bg::scenery+63
	.byte	chr_slot_bg::scenery+64
	.byte	chr_slot_bg::scenery+17
	.byte	chr_slot_bg::scenery+26
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+23
	.byte	chr_slot_bg::scenery+94
	.byte	chr_slot_bg::scenery+95
	.byte	chr_slot_bg::scenery+25
	.byte	chr_slot_bg::scenery+26
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_31
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+100
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+100
	.byte	chr_slot_bg::scenery+101
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+6
	.byte	chr_slot_bg::scenery+7
	.byte	chr_slot_bg::scenery+24
	.byte	chr_slot_bg::scenery+24
	.byte	chr_slot_bg::scenery+9
	.byte	chr_slot_bg::scenery+10
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+6
	.byte	chr_slot_bg::scenery+15
	.byte	chr_slot_bg::scenery+79
	.byte	chr_slot_bg::scenery+80
	.byte	chr_slot_bg::scenery+17
	.byte	chr_slot_bg::scenery+10
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+6
	.byte	chr_slot_bg::scenery+7
	.byte	chr_slot_bg::scenery+24
	.byte	chr_slot_bg::scenery+24
	.byte	chr_slot_bg::scenery+9
	.byte	chr_slot_bg::scenery+10
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_30
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+100
	.byte	chr_slot_bg::scenery+101
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+101
	.byte	chr_slot_bg::scenery+100
	.byte	chr_slot_bg::scenery+101
	.byte	chr_slot_bg::blank_03
	.byte	chr_slot_bg::blank_03
	.byte	chr_slot_bg::blank_03
	.byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+23
	.byte	chr_slot_bg::scenery+8
	.byte	chr_slot_bg::scenery+8
	.byte	chr_slot_bg::scenery+25
	.byte	chr_slot_bg::scenery+26
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+31
	.byte	chr_slot_bg::scenery+32
	.byte	chr_slot_bg::scenery+32
	.byte	chr_slot_bg::scenery+33
	.byte	chr_slot_bg::scenery+26
	.byte	chr_slot_bg::scenery+0
	.byte	chr_slot_bg::scenery+22
	.byte	chr_slot_bg::scenery+23
	.byte	chr_slot_bg::scenery+8
	.byte	chr_slot_bg::scenery+8
	.byte	chr_slot_bg::scenery+25
	.byte	chr_slot_bg::scenery+26
	.byte	chr_slot_bg::blank_03
	.byte	chr_slot_bg::blank_03
	.byte	chr_slot_bg::blank_03
	.byte	chr_slot_bg::scenery+100
	.byte	chr_slot_bg::scenery+101
	.byte	chr_slot_bg::scenery+100
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_26+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_27+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_28+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	.byte	chr_slot_bg::scenery+97
	.byte	chr_slot_bg::scenery+96
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_29+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	.byte	chr_slot_bg::scenery+99
	.byte	chr_slot_bg::scenery+98
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$00
	.byte	NMI_REPEAT|9, PPU_BG_COLOR_LINE_2_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$09
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_2)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$0A
	.byte	NMI_REPEAT|4, PPU_BG_COLOR_LINE_0_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$0E
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_2)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$12
	.byte	NMI_REPEAT|4, PPU_BG_COLOR_LINE_0_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$16
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$1A
	.byte	NMI_REPEAT|4, ((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$1E
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$20
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_2)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$22
	.byte	NMI_REPEAT|4, PPU_BG_COLOR_LINE_1_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$26
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_1)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	PPU_BG_COLOR_LINE_1_ALL
	.byte	PPU_BG_COLOR_LINE_1_ALL
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_1)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_2)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$32
	.byte	NMI_REPEAT|4, ((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$36
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$38
	.byte	NMI_REPEAT|8, PPU_BG_COLOR_LINE_0_ALL

	.byte	NMI_LIST_END_FDS
