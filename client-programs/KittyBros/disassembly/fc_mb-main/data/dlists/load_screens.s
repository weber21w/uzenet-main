.include	"sys/ppu.i"

.include	"const.i"
.include	"chr_ext.i"

.segment	"PR_SIDEA_CODE"

	.export dlist_load_screen_a
dlist_load_screen_a:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$54
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_15
	.byte	NMI_REPEAT|9, chr_pr_sidea_a::base+$55

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_24
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$56
	.byte	chr_pr_sidea_a::base+$E6
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$00
	.byte	chr_pr_sidea_a::base+$01
	.byte	chr_pr_sidea_a::base+$02
	.byte	chr_pr_sidea_a::base+$03
	.byte	chr_pr_sidea_a::base+$04
	.byte	chr_pr_sidea_a::base+$05
	.byte	chr_pr_sidea_a::base+$06
	.byte	chr_pr_sidea_a::base+$07
	.byte	chr_pr_sidea_a::base+$08
	.byte	chr_pr_sidea_a::base+$09
	.byte	chr_pr_sidea_a::base+$0A
	.byte	chr_pr_sidea_a::base+$0B
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$10
	.byte	chr_pr_sidea_a::base+$11
	.byte	chr_pr_sidea_a::base+$12
	.byte	chr_pr_sidea_a::base+$13
	.byte	chr_pr_sidea_a::base+$14
	.byte	chr_pr_sidea_a::base+$15
	.byte	chr_pr_sidea_a::base+$16
	.byte	chr_pr_sidea_a::base+$17
	.byte	chr_pr_sidea_a::base+$18
	.byte	chr_pr_sidea_a::base+$19
	.byte	chr_pr_sidea_a::base+$1A
	.byte	chr_pr_sidea_a::base+$1B
	.byte	chr_pr_sidea_a::base+$1C
	.byte	chr_pr_sidea_a::base+$E6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$20
	.byte	chr_pr_sidea_a::base+$21
	.byte	chr_pr_sidea_a::base+$22
	.byte	chr_pr_sidea_a::base+$23
	.byte	chr_pr_sidea_a::base+$24
	.byte	chr_pr_sidea_a::base+$25
	.byte	chr_pr_sidea_a::base+$26
	.byte	chr_pr_sidea_a::base+$27
	.byte	chr_pr_sidea_a::base+$28
	.byte	chr_pr_sidea_a::base+$29
	.byte	chr_pr_sidea_a::base+$2A
	.byte	chr_pr_sidea_a::base+$2B
	.byte	chr_pr_sidea_a::base+$2C
	.byte	chr_pr_sidea_a::base+$E6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$30
	.byte	chr_pr_sidea_a::base+$31
	.byte	chr_pr_sidea_a::base+$32
	.byte	chr_pr_sidea_a::base+$33
	.byte	chr_pr_sidea_a::base+$34
	.byte	chr_pr_sidea_a::base+$35
	.byte	chr_pr_sidea_a::base+$36
	.byte	chr_pr_sidea_a::base+$37
	.byte	chr_pr_sidea_a::base+$38
	.byte	chr_pr_sidea_a::base+$39
	.byte	chr_pr_sidea_a::base+$3A
	.byte	chr_pr_sidea_a::base+$3B
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$40
	.byte	chr_pr_sidea_a::base+$41
	.byte	chr_pr_sidea_a::base+$42
	.byte	chr_pr_sidea_a::base+$43
	.byte	chr_pr_sidea_a::base+$44
	.byte	chr_pr_sidea_a::base+$45
	.byte	chr_pr_sidea_a::base+$46
	.byte	chr_pr_sidea_a::base+$47
	.byte	chr_pr_sidea_a::base+$48
	.byte	chr_pr_sidea_a::base+$49
	.byte	chr_pr_sidea_a::base+$4A
	.byte	chr_pr_sidea_a::base+$4B
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$50
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_15
	.byte	NMI_REPEAT|9, chr_pr_sidea_a::base+$51

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_24
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$52
	.byte	chr_pr_sidea_a::base+$53
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$E6
	.byte	chr_pr_sidea_a::base+$E6
	.byte	chr_pr_sidea_a::base+$E6
	.byte	chr_pr_sidea_a::base+$70
	.byte	chr_pr_sidea_a::base+$E6
	.byte	chr_pr_sidea_a::base+$E6
	.byte	chr_pr_sidea_a::base+$E6
	.byte	chr_pr_sidea_a::base+$74
	.byte	chr_pr_sidea_a::base+$75
	.byte	chr_pr_sidea_a::base+$E6
	.byte	chr_pr_sidea_a::base+$E6
	.byte	chr_pr_sidea_a::base+$E6
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_12
	.byte	NMI_REPEAT|4, chr_pr_sidea_a::base+$D6

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_16
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$7F
	.byte	chr_pr_sidea_a::base+$80
	.byte	chr_pr_sidea_a::base+$81
	.byte	chr_pr_sidea_a::base+$82
	.byte	chr_pr_sidea_a::base+$83
	.byte	chr_pr_sidea_a::base+$84
	.byte	chr_pr_sidea_a::base+$85
	.byte	chr_pr_sidea_a::base+$F6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_24
	.byte	NMI_REPEAT|4, chr_pr_sidea_a::base+$D6

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_12
	.byte	NMI_REPEAT|4, chr_pr_sidea_a::base+$D6

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_16
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$F6
	.byte	chr_pr_sidea_a::base+$90
	.byte	chr_pr_sidea_a::base+$91
	.byte	chr_pr_sidea_a::base+$92
	.byte	chr_pr_sidea_a::base+$93
	.byte	chr_pr_sidea_a::base+$94
	.byte	chr_pr_sidea_a::base+$95
	.byte	chr_pr_sidea_a::base+$F6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_24
	.byte	NMI_REPEAT|4, chr_pr_sidea_a::base+$D6

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_12
	.byte	NMI_REPEAT|4, chr_pr_sidea_a::base+$D6

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_16
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$F6
	.byte	chr_pr_sidea_a::base+$A0
	.byte	chr_pr_sidea_a::base+$A1
	.byte	chr_pr_sidea_a::base+$A2
	.byte	chr_pr_sidea_a::base+$A3
	.byte	chr_pr_sidea_a::base+$A4
	.byte	chr_pr_sidea_a::base+$A5
	.byte	chr_pr_sidea_a::base+$F6
	.byte	chr_pr_sidea_a::base+$F6
	.byte	chr_pr_sidea_a::base+$F6
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_12
	.byte	NMI_REPEAT|4, chr_pr_sidea_a::base+$D6

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_16
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$7E
	.byte	chr_pr_sidea_a::base+$B0
	.byte	chr_pr_sidea_a::base+$B1
	.byte	chr_pr_sidea_a::base+$B2
	.byte	chr_pr_sidea_a::base+$B3
	.byte	chr_pr_sidea_a::base+$B4
	.byte	chr_pr_sidea_a::base+$B5
	.byte	chr_pr_sidea_a::base+$B6
	.byte	chr_pr_sidea_a::base+$99
	.byte	chr_pr_sidea_a::base+$9A
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_12
	.byte	NMI_REPEAT|4, chr_pr_sidea_a::base+$D6

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_16
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$E7
	.byte	chr_pr_sidea_a::base+$C0
	.byte	chr_pr_sidea_a::base+$C1
	.byte	chr_pr_sidea_a::base+$C2
	.byte	chr_pr_sidea_a::base+$C3
	.byte	chr_pr_sidea_a::base+$C4
	.byte	chr_pr_sidea_a::base+$C5
	.byte	chr_pr_sidea_a::base+$C6
	.byte	chr_pr_sidea_a::base+$60
	.byte	chr_pr_sidea_a::base+$61
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_12
	.byte	NMI_REPEAT|4, chr_pr_sidea_a::base+$D6

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_16
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$F7
	.byte	chr_pr_sidea_a::base+$D0
	.byte	chr_pr_sidea_a::base+$D1
	.byte	chr_pr_sidea_a::base+$D2
	.byte	chr_pr_sidea_a::base+$D3
	.byte	chr_pr_sidea_a::base+$D4
	.byte	chr_pr_sidea_a::base+$D5
	.byte	chr_pr_sidea_a::base+$F6
	.byte	chr_pr_sidea_a::base+$62
	.byte	chr_pr_sidea_a::base+$63
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_12
	.byte	NMI_REPEAT|4, chr_pr_sidea_a::base+$F6

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_16
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$71
	.byte	chr_pr_sidea_a::base+$E0
	.byte	chr_pr_sidea_a::base+$E1
	.byte	chr_pr_sidea_a::base+$E2
	.byte	chr_pr_sidea_a::base+$E3
	.byte	chr_pr_sidea_a::base+$E4
	.byte	chr_pr_sidea_a::base+$E5
	.byte	chr_pr_sidea_a::base+$E6
	.byte	chr_pr_sidea_a::base+$64
	.byte	chr_pr_sidea_a::base+$65
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$0C
	.byte	chr_pr_sidea_a::base+$0D
	.byte	chr_pr_sidea_a::base+$0E
	.byte	chr_pr_sidea_a::base+$0F
	.byte	chr_pr_sidea_a::base+$72
	.byte	chr_pr_sidea_a::base+$F0
	.byte	chr_pr_sidea_a::base+$F1
	.byte	chr_pr_sidea_a::base+$F2
	.byte	chr_pr_sidea_a::base+$F3
	.byte	chr_pr_sidea_a::base+$F4
	.byte	chr_pr_sidea_a::base+$F5
	.byte	chr_pr_sidea_a::base+$E6
	.byte	chr_pr_sidea_a::base+$3C
	.byte	chr_pr_sidea_a::base+$4C
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$1D
	.byte	chr_pr_sidea_a::base+$1E
	.byte	chr_pr_sidea_a::base+$1F
	.byte	chr_pr_sidea_a::base+$7D
	.byte	chr_pr_sidea_a::base+$3F
	.byte	chr_pr_sidea_a::base+$76
	.byte	chr_pr_sidea_a::base+$77
	.byte	chr_pr_sidea_a::base+$78
	.byte	chr_pr_sidea_a::base+$79
	.byte	chr_pr_sidea_a::base+$7A
	.byte	chr_pr_sidea_a::base+$7B
	.byte	chr_pr_sidea_a::base+$E6
	.byte	chr_pr_sidea_a::base+$F8
	.byte	chr_pr_sidea_a::base+$F9
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$F6
	.byte	chr_pr_sidea_a::base+$2D
	.byte	chr_pr_sidea_a::base+$2E
	.byte	chr_pr_sidea_a::base+$2F
	.byte	chr_pr_sidea_a::base+$4D
	.byte	chr_pr_sidea_a::base+$86
	.byte	chr_pr_sidea_a::base+$87
	.byte	chr_pr_sidea_a::base+$88
	.byte	chr_pr_sidea_a::base+$89
	.byte	chr_pr_sidea_a::base+$8A
	.byte	chr_pr_sidea_a::base+$E6
	.byte	chr_pr_sidea_a::base+$E6
	.byte	chr_pr_sidea_a::base+$F6
	.byte	chr_pr_sidea_a::base+$F6
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$3D
	.byte	chr_pr_sidea_a::base+$3E
	.byte	chr_pr_sidea_a::base+$4E
	.byte	chr_pr_sidea_a::base+$4F
	.byte	chr_pr_sidea_a::base+$86
	.byte	chr_pr_sidea_a::base+$96
	.byte	chr_pr_sidea_a::base+$97
	.byte	chr_pr_sidea_a::base+$98
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_22
	.byte	NMI_REPEAT|6, chr_pr_sidea_a::base+$D6

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$F6
	.byte	chr_pr_sidea_a::base+$F6
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$57
	.byte	chr_pr_sidea_a::base+$58
	.byte	chr_pr_sidea_a::base+$59
	.byte	chr_pr_sidea_a::base+$5A
	.byte	chr_pr_sidea_a::base+$5B
	.byte	chr_pr_sidea_a::base+$5C
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_23
	.byte	NMI_REPEAT|5, chr_pr_sidea_a::base+$D6

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$F6
	.byte	chr_pr_sidea_a::base+$5E
	.byte	chr_pr_sidea_a::base+$5F
	.byte	chr_pr_sidea_a::base+$67
	.byte	chr_pr_sidea_a::base+$68
	.byte	chr_pr_sidea_a::base+$69
	.byte	chr_pr_sidea_a::base+$6A
	.byte	chr_pr_sidea_a::base+$6B
	.byte	chr_pr_sidea_a::base+$6C
	.byte	chr_pr_sidea_a::base+$5D
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_24
	.byte	NMI_REPEAT|4, chr_pr_sidea_a::base+$D6

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$D6
	.byte	chr_pr_sidea_a::base+$F6
	.byte	chr_pr_sidea_a::base+$6E
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_16
	.byte	NMI_REPEAT|7, chr_pr_sidea_a::base+$6F

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_23
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$6D
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_24
	.byte	NMI_REPEAT|4, chr_pr_sidea_a::base+$D6

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$8B
	.byte	chr_pr_sidea_a::base+$8C
	.byte	chr_pr_sidea_a::base+$8C
	.byte	chr_pr_sidea_a::base+$8C
	.byte	chr_pr_sidea_a::base+$8C
	.byte	chr_pr_sidea_a::base+$8C
	.byte	chr_pr_sidea_a::base+$8F
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_2
	.byte	NMI_INC_ROW|NMI_REPEAT|11, chr_pr_sidea_a::base+$9B

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_3
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_4
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_5
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_6
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_7
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	.byte	chr_pr_sidea_a::base+$CB
	.byte	chr_pr_sidea_a::base+$CA
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$9F
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_8
	.byte	NMI_INC_ROW|NMI_REPEAT|10, chr_pr_sidea_a::base+$AF

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$A7
	.byte	chr_pr_sidea_a::base+$C7
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_9
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$A7
	.byte	chr_pr_sidea_a::base+$C7
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_9
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$B7
	.byte	chr_pr_sidea_a::base+$D7
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$A7
	.byte	chr_pr_sidea_a::base+$C7
	.byte	chr_pr_sidea_a::base+$A7
	.byte	chr_pr_sidea_a::base+$B7
	.byte	chr_pr_sidea_a::base+$D7
	.byte	chr_pr_sidea_a::base+$BB
	.byte	chr_pr_sidea_a::base+$BC
	.byte	chr_pr_sidea_a::base+$BC
	.byte	chr_pr_sidea_a::base+$BC
	.byte	chr_pr_sidea_a::base+$BC
	.byte	chr_pr_sidea_a::base+$BC
	.byte	chr_pr_sidea_a::base+$BF
	.byte	chr_pr_sidea_a::base+$B7
	.byte	chr_pr_sidea_a::base+$D7
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_a::base+$B7
	.byte	chr_pr_sidea_a::base+$D7
	.byte	chr_pr_sidea_a::base+$B7
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$00
	.byte	NMI_REPEAT|11, PPU_BG_COLOR_LINE_2_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$0B
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_1)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_2)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$0F
	.byte	NMI_REPEAT|4, PPU_BG_COLOR_LINE_2_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$13
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_1)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_2)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_1_ALL
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$20
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_3)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_3)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$27
	.byte	NMI_REPEAT|4, PPU_BG_COLOR_LINE_2_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$2B
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)
	.byte	PPU_BG_COLOR_LINE_1_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_3)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)
	.byte	PPU_BG_COLOR_LINE_1_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$38
	.byte	NMI_REPEAT|8, ((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)

	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_26+PPU_BG_COL_0
	.byte	NMI_REPEAT|48, chr_pr_sidea_a::base+$7C

	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_27+PPU_BG_COL_16
	.byte	NMI_REPEAT|48, chr_pr_sidea_a::base+$7C

	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_29+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_pr_sidea_a::base+$7C

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
	.export dlist_load_screen_b
dlist_load_screen_b:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_0+PPU_BG_COL_1
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$08
	.byte	chr_pr_sidea_b::base+$09
	.byte	chr_pr_sidea_b::base+$0A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_0+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$08
	.byte	chr_pr_sidea_b::base+$09
	.byte	chr_pr_sidea_b::base+$0A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_0+PPU_BG_COL_19
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$08
	.byte	chr_pr_sidea_b::base+$09
	.byte	chr_pr_sidea_b::base+$0A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_0+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$08
	.byte	chr_pr_sidea_b::base+$09
	.byte	chr_pr_sidea_b::base+$0A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_1+PPU_BG_COL_1
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$18
	.byte	chr_pr_sidea_b::base+$19
	.byte	chr_pr_sidea_b::base+$1A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_1+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$18
	.byte	chr_pr_sidea_b::base+$19
	.byte	chr_pr_sidea_b::base+$1A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_1+PPU_BG_COL_19
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$18
	.byte	chr_pr_sidea_b::base+$19
	.byte	chr_pr_sidea_b::base+$1A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_1+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$18
	.byte	chr_pr_sidea_b::base+$19
	.byte	chr_pr_sidea_b::base+$1A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_2+PPU_BG_COL_1
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$28
	.byte	chr_pr_sidea_b::base+$29
	.byte	chr_pr_sidea_b::base+$2A
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::base+$08
	.byte	chr_pr_sidea_b::base+$09
	.byte	chr_pr_sidea_b::base+$0A
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::base+$28
	.byte	chr_pr_sidea_b::base+$29
	.byte	chr_pr_sidea_b::base+$2A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_2+PPU_BG_COL_19
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$28
	.byte	chr_pr_sidea_b::base+$29
	.byte	chr_pr_sidea_b::base+$2A
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::base+$08
	.byte	chr_pr_sidea_b::base+$09
	.byte	chr_pr_sidea_b::base+$0A
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::base+$28
	.byte	chr_pr_sidea_b::base+$29
	.byte	chr_pr_sidea_b::base+$2A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$18
	.byte	chr_pr_sidea_b::base+$19
	.byte	chr_pr_sidea_b::base+$1A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$18
	.byte	chr_pr_sidea_b::base+$19
	.byte	chr_pr_sidea_b::base+$1A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$28
	.byte	chr_pr_sidea_b::base+$29
	.byte	chr_pr_sidea_b::base+$2A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_10
	.byte	NMI_REPEAT|14, chr_pr_sidea_b::base+$77

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$28
	.byte	chr_pr_sidea_b::base+$29
	.byte	chr_pr_sidea_b::base+$2A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_1
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$08
	.byte	chr_pr_sidea_b::base+$09
	.byte	chr_pr_sidea_b::base+$0A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_10
	.byte	NMI_REPEAT|10, chr_pr_sidea_b::base+$77

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_20
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$03
	.byte	chr_pr_sidea_b::base+$04
	.byte	chr_pr_sidea_b::base+$77
	.byte	chr_pr_sidea_b::base+$77
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$08
	.byte	chr_pr_sidea_b::base+$09
	.byte	chr_pr_sidea_b::base+$0A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_1
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$18
	.byte	chr_pr_sidea_b::base+$19
	.byte	chr_pr_sidea_b::base+$1A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_10
	.byte	NMI_REPEAT|9, chr_pr_sidea_b::base+$78

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_19
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$05
	.byte	chr_pr_sidea_b::base+$84
	.byte	chr_pr_sidea_b::base+$85
	.byte	chr_pr_sidea_b::base+$06
	.byte	chr_pr_sidea_b::base+$78
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$18
	.byte	chr_pr_sidea_b::base+$19
	.byte	chr_pr_sidea_b::base+$1A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_1
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$28
	.byte	chr_pr_sidea_b::base+$29
	.byte	chr_pr_sidea_b::base+$2A
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::base+$08
	.byte	chr_pr_sidea_b::base+$09
	.byte	chr_pr_sidea_b::base+$0A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_10
	.byte	NMI_REPEAT|4, chr_pr_sidea_b::base+$C8

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_14
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$20
	.byte	chr_pr_sidea_b::base+$21
	.byte	chr_pr_sidea_b::base+$22
	.byte	chr_pr_sidea_b::base+$23
	.byte	chr_pr_sidea_b::base+$C8
	.byte	chr_pr_sidea_b::base+$C8
	.byte	chr_pr_sidea_b::base+$94
	.byte	chr_pr_sidea_b::base+$95
	.byte	chr_pr_sidea_b::base+$C8
	.byte	chr_pr_sidea_b::base+$C8
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::base+$08
	.byte	chr_pr_sidea_b::base+$09
	.byte	chr_pr_sidea_b::base+$0A
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::base+$28
	.byte	chr_pr_sidea_b::base+$29
	.byte	chr_pr_sidea_b::base+$2A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$18
	.byte	chr_pr_sidea_b::base+$19
	.byte	chr_pr_sidea_b::base+$1A
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::base+$C8
	.byte	chr_pr_sidea_b::base+$C8
	.byte	chr_pr_sidea_b::base+$C8
	.byte	chr_pr_sidea_b::base+$24
	.byte	chr_pr_sidea_b::base+$30
	.byte	chr_pr_sidea_b::base+$31
	.byte	chr_pr_sidea_b::base+$32
	.byte	chr_pr_sidea_b::base+$33
	.byte	chr_pr_sidea_b::base+$34
	.byte	chr_pr_sidea_b::base+$C8
	.byte	chr_pr_sidea_b::base+$A4
	.byte	chr_pr_sidea_b::base+$A5
	.byte	chr_pr_sidea_b::base+$C8
	.byte	chr_pr_sidea_b::base+$C8
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::base+$18
	.byte	chr_pr_sidea_b::base+$19
	.byte	chr_pr_sidea_b::base+$1A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$28
	.byte	chr_pr_sidea_b::base+$29
	.byte	chr_pr_sidea_b::base+$2A
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::base+$C8
	.byte	chr_pr_sidea_b::base+$C8
	.byte	chr_pr_sidea_b::base+$C8
	.byte	chr_pr_sidea_b::base+$00
	.byte	chr_pr_sidea_b::base+$40
	.byte	chr_pr_sidea_b::base+$41
	.byte	chr_pr_sidea_b::base+$42
	.byte	chr_pr_sidea_b::base+$43
	.byte	chr_pr_sidea_b::base+$10
	.byte	chr_pr_sidea_b::base+$C8
	.byte	chr_pr_sidea_b::base+$B4
	.byte	chr_pr_sidea_b::base+$B5
	.byte	chr_pr_sidea_b::base+$C8
	.byte	chr_pr_sidea_b::base+$C8
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::base+$28
	.byte	chr_pr_sidea_b::base+$29
	.byte	chr_pr_sidea_b::base+$2A
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::base+$08
	.byte	chr_pr_sidea_b::base+$09
	.byte	chr_pr_sidea_b::base+$0A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_10
	.byte	NMI_REPEAT|4, chr_pr_sidea_b::base+$89

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_14
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$50
	.byte	chr_pr_sidea_b::base+$51
	.byte	chr_pr_sidea_b::base+$52
	.byte	chr_pr_sidea_b::base+$53
	.byte	chr_pr_sidea_b::base+$89
	.byte	chr_pr_sidea_b::base+$89
	.byte	chr_pr_sidea_b::base+$C4
	.byte	chr_pr_sidea_b::base+$C5
	.byte	chr_pr_sidea_b::base+$89
	.byte	chr_pr_sidea_b::base+$89
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$18
	.byte	chr_pr_sidea_b::base+$19
	.byte	chr_pr_sidea_b::base+$1A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_10
	.byte	NMI_REPEAT|4, chr_pr_sidea_b::base+$B8

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_14
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$60
	.byte	chr_pr_sidea_b::base+$61
	.byte	chr_pr_sidea_b::base+$62
	.byte	chr_pr_sidea_b::base+$63
	.byte	chr_pr_sidea_b::base+$B8
	.byte	chr_pr_sidea_b::base+$B8
	.byte	chr_pr_sidea_b::base+$D4
	.byte	chr_pr_sidea_b::base+$D5
	.byte	chr_pr_sidea_b::base+$B8
	.byte	chr_pr_sidea_b::base+$B8
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_29
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$28
	.byte	chr_pr_sidea_b::base+$29
	.byte	chr_pr_sidea_b::base+$2A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_10
	.byte	NMI_REPEAT|4, chr_pr_sidea_b::base+$B8

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_14
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$70
	.byte	chr_pr_sidea_b::base+$71
	.byte	chr_pr_sidea_b::base+$72
	.byte	chr_pr_sidea_b::base+$73
	.byte	chr_pr_sidea_b::base+$B8
	.byte	chr_pr_sidea_b::base+$B8
	.byte	chr_pr_sidea_b::base+$E4
	.byte	chr_pr_sidea_b::base+$E5
	.byte	chr_pr_sidea_b::base+$B8
	.byte	chr_pr_sidea_b::base+$B8
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_28
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$0C
	.byte	chr_pr_sidea_b::base+$0D
	.byte	chr_pr_sidea_b::base+$0E
	.byte	chr_pr_sidea_b::base+$0F
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_10
	.byte	NMI_REPEAT|4, chr_pr_sidea_b::base+$B8

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_14
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$80
	.byte	chr_pr_sidea_b::base+$81
	.byte	chr_pr_sidea_b::base+$82
	.byte	chr_pr_sidea_b::base+$83
	.byte	chr_pr_sidea_b::base+$B8
	.byte	chr_pr_sidea_b::base+$B8
	.byte	chr_pr_sidea_b::base+$F4
	.byte	chr_pr_sidea_b::base+$F5
	.byte	chr_pr_sidea_b::base+$B8
	.byte	chr_pr_sidea_b::base+$B8
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_b::base+$3A
	.byte	chr_pr_sidea_b::base+$3B
	.byte	chr_pr_sidea_b::base+$3C
	.byte	chr_pr_sidea_b::base+$3D
	.byte	chr_pr_sidea_b::base+$3E
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$8C
	.byte	chr_pr_sidea_b::base+$8D
	.byte	chr_pr_sidea_b::base+$8B
	.byte	chr_pr_sidea_b::base+$8C
	.byte	chr_pr_sidea_b::base+$8D
	.byte	chr_pr_sidea_b::base+$8E
	.byte	chr_pr_sidea_b::base+$8F
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_10
	.byte	NMI_REPEAT|4, chr_pr_sidea_b::base+$78

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_14
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$90
	.byte	chr_pr_sidea_b::base+$91
	.byte	chr_pr_sidea_b::base+$92
	.byte	chr_pr_sidea_b::base+$93
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_18
	.byte	NMI_REPEAT|6, chr_pr_sidea_b::base+$78

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$4A
	.byte	chr_pr_sidea_b::base+$4B
	.byte	chr_pr_sidea_b::base+$4C
	.byte	chr_pr_sidea_b::base+$4D
	.byte	chr_pr_sidea_b::base+$4E
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$99
	.byte	chr_pr_sidea_b::base+$9A
	.byte	chr_pr_sidea_b::base+$9B
	.byte	chr_pr_sidea_b::base+$9C
	.byte	chr_pr_sidea_b::base+$9D
	.byte	chr_pr_sidea_b::base+$9E
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_10
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$79
	.byte	chr_pr_sidea_b::base+$77
	.byte	chr_pr_sidea_b::base+$77
	.byte	chr_pr_sidea_b::base+$77
	.byte	chr_pr_sidea_b::base+$A0
	.byte	chr_pr_sidea_b::base+$A1
	.byte	chr_pr_sidea_b::base+$A2
	.byte	chr_pr_sidea_b::base+$A3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_18
	.byte	NMI_REPEAT|6, chr_pr_sidea_b::base+$77

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$5A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_28
	.byte	NMI_REPEAT|4, chr_pr_sidea_b::base+$5B

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$AA
	.byte	chr_pr_sidea_b::base+$AA
	.byte	chr_pr_sidea_b::base+$AB
	.byte	chr_pr_sidea_b::base+$AC
	.byte	chr_pr_sidea_b::base+$AD
	.byte	chr_pr_sidea_b::base+$AE
	.byte	chr_pr_sidea_b::base+$AF
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_10
	.byte	NMI_REPEAT|4, chr_pr_sidea_b::base+$77

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_14
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$B0
	.byte	chr_pr_sidea_b::base+$B1
	.byte	chr_pr_sidea_b::base+$B2
	.byte	chr_pr_sidea_b::base+$B3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_18
	.byte	NMI_REPEAT|6, chr_pr_sidea_b::base+$77

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_28
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$6B
	.byte	chr_pr_sidea_b::base+$6C
	.byte	chr_pr_sidea_b::base+$6C
	.byte	chr_pr_sidea_b::base+$6C
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$AA
	.byte	chr_pr_sidea_b::base+$99
	.byte	chr_pr_sidea_b::base+$BB
	.byte	chr_pr_sidea_b::base+$BC
	.byte	chr_pr_sidea_b::base+$BD
	.byte	chr_pr_sidea_b::base+$BE
	.byte	chr_pr_sidea_b::base+$BF
	.byte	chr_pr_sidea_b::base+$BA
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_10
	.byte	NMI_REPEAT|4, chr_pr_sidea_b::base+$77

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_14
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$C0
	.byte	chr_pr_sidea_b::base+$C1
	.byte	chr_pr_sidea_b::base+$C2
	.byte	chr_pr_sidea_b::base+$C3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_18
	.byte	NMI_REPEAT|6, chr_pr_sidea_b::base+$77

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_28
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$7B
	.byte	chr_pr_sidea_b::base+$5C
	.byte	chr_pr_sidea_b::base+$5D
	.byte	chr_pr_sidea_b::base+$5E
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$98
	.byte	chr_pr_sidea_b::base+$A9
	.byte	chr_pr_sidea_b::base+$CB
	.byte	chr_pr_sidea_b::base+$CC
	.byte	chr_pr_sidea_b::base+$CD
	.byte	chr_pr_sidea_b::base+$CE
	.byte	chr_pr_sidea_b::base+$CF
	.byte	chr_pr_sidea_b::base+$CA
	.byte	chr_pr_sidea_b::base+$B9
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_10
	.byte	NMI_REPEAT|4, chr_pr_sidea_b::base+$78

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_14
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$D0
	.byte	chr_pr_sidea_b::base+$D1
	.byte	chr_pr_sidea_b::base+$D2
	.byte	chr_pr_sidea_b::base+$D3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_18
	.byte	NMI_REPEAT|6, chr_pr_sidea_b::base+$78

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_28
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$7B
	.byte	chr_pr_sidea_b::base+$7C
	.byte	chr_pr_sidea_b::base+$6D
	.byte	chr_pr_sidea_b::base+$6E
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_0
	.byte	NMI_REPEAT|7, chr_pr_sidea_b::base+$5B

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_7
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$C9
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_10
	.byte	NMI_REPEAT|4, chr_pr_sidea_b::base+$C8

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_14
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$E0
	.byte	chr_pr_sidea_b::base+$E1
	.byte	chr_pr_sidea_b::base+$E2
	.byte	chr_pr_sidea_b::base+$E3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_18
	.byte	NMI_REPEAT|6, chr_pr_sidea_b::base+$C8

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_28
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$7B
	.byte	chr_pr_sidea_b::base+$79
	.byte	chr_pr_sidea_b::base+$79
	.byte	chr_pr_sidea_b::base+$79
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_0
	.byte	NMI_REPEAT|6, chr_pr_sidea_b::base+$6C

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$DF
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_10
	.byte	NMI_REPEAT|4, chr_pr_sidea_b::base+$C8

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_14
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$F0
	.byte	chr_pr_sidea_b::base+$F1
	.byte	chr_pr_sidea_b::base+$F2
	.byte	chr_pr_sidea_b::base+$F3
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_18
	.byte	NMI_REPEAT|6, chr_pr_sidea_b::base+$C8

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_28
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$86
	.byte	chr_pr_sidea_b::base+$87
	.byte	chr_pr_sidea_b::base+$C6
	.byte	chr_pr_sidea_b::base+$C7
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$77
	.byte	chr_pr_sidea_b::base+$77
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_2
	.byte	NMI_REPEAT|4, chr_pr_sidea_b::base+$79

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$EF
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_10
	.byte	NMI_REPEAT|4, chr_pr_sidea_b::base+$C8

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_14
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$44
	.byte	chr_pr_sidea_b::base+$45
	.byte	chr_pr_sidea_b::base+$46
	.byte	chr_pr_sidea_b::base+$47
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_18
	.byte	NMI_REPEAT|6, chr_pr_sidea_b::base+$C8

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$96
	.byte	chr_pr_sidea_b::base+$97
	.byte	chr_pr_sidea_b::base+$E7
	.byte	chr_pr_sidea_b::base+$E6
	.byte	chr_pr_sidea_b::base+$E7
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$C7
	.byte	chr_pr_sidea_b::base+$C6
	.byte	chr_pr_sidea_b::base+$C7
	.byte	chr_pr_sidea_b::base+$C6
	.byte	chr_pr_sidea_b::base+$C7
	.byte	chr_pr_sidea_b::base+$EB
	.byte	chr_pr_sidea_b::base+$EC
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_10
	.byte	NMI_REPEAT|4, chr_pr_sidea_b::base+$89

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_14
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$54
	.byte	chr_pr_sidea_b::base+$55
	.byte	chr_pr_sidea_b::base+$56
	.byte	chr_pr_sidea_b::base+$57
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_18
	.byte	NMI_REPEAT|6, chr_pr_sidea_b::base+$89

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$A6
	.byte	chr_pr_sidea_b::base+$D6
	.byte	chr_pr_sidea_b::base+$D7
	.byte	chr_pr_sidea_b::base+$D6
	.byte	chr_pr_sidea_b::base+$D7
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$97
	.byte	chr_pr_sidea_b::base+$E7
	.byte	chr_pr_sidea_b::base+$E6
	.byte	chr_pr_sidea_b::base+$E7
	.byte	chr_pr_sidea_b::base+$E6
	.byte	chr_pr_sidea_b::base+$E7
	.byte	chr_pr_sidea_b::base+$FC
	.byte	chr_pr_sidea_b::base+$FD
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_10
	.byte	NMI_REPEAT|4, chr_pr_sidea_b::base+$B8

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_14
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$64
	.byte	chr_pr_sidea_b::base+$65
	.byte	chr_pr_sidea_b::base+$66
	.byte	chr_pr_sidea_b::base+$67
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_18
	.byte	NMI_REPEAT|6, chr_pr_sidea_b::base+$B8

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_27
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$B6
	.byte	chr_pr_sidea_b::base+$E6
	.byte	chr_pr_sidea_b::base+$E7
	.byte	chr_pr_sidea_b::base+$E6
	.byte	chr_pr_sidea_b::base+$E7
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$D6
	.byte	chr_pr_sidea_b::base+$D7
	.byte	chr_pr_sidea_b::base+$D6
	.byte	chr_pr_sidea_b::base+$D7
	.byte	chr_pr_sidea_b::base+$D6
	.byte	chr_pr_sidea_b::base+$D7
	.byte	chr_pr_sidea_b::base+$D6
	.byte	chr_pr_sidea_b::base+$EE
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_10
	.byte	NMI_REPEAT|4, chr_pr_sidea_b::base+$F6

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_14
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$74
	.byte	chr_pr_sidea_b::base+$75
	.byte	chr_pr_sidea_b::base+$75
	.byte	chr_pr_sidea_b::base+$76
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_18
	.byte	NMI_REPEAT|6, chr_pr_sidea_b::base+$F6

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_24+PPU_BG_COL_26
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$D8
	.byte	chr_pr_sidea_b::base+$B7
	.byte	chr_pr_sidea_b::base+$D6
	.byte	chr_pr_sidea_b::base+$D7
	.byte	chr_pr_sidea_b::base+$D6
	.byte	chr_pr_sidea_b::base+$D7
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$E6
	.byte	chr_pr_sidea_b::base+$E7
	.byte	chr_pr_sidea_b::base+$E6
	.byte	chr_pr_sidea_b::base+$E7
	.byte	chr_pr_sidea_b::base+$E6
	.byte	chr_pr_sidea_b::base+$E7
	.byte	chr_pr_sidea_b::base+$E6
	.byte	chr_pr_sidea_b::base+$FE
	.byte	chr_pr_sidea_b::base+$ED
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_10
	.byte	NMI_REPEAT|4, chr_pr_sidea_b::base+$F6

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_14
	.byte	NMI_REPEAT|4, chr_pr_sidea_b::base+$B8

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_18
	.byte	NMI_REPEAT|6, chr_pr_sidea_b::base+$F6

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_25+PPU_BG_COL_26
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$E8
	.byte	chr_pr_sidea_b::base+$E7
	.byte	chr_pr_sidea_b::base+$E6
	.byte	chr_pr_sidea_b::base+$E7
	.byte	chr_pr_sidea_b::base+$E6
	.byte	chr_pr_sidea_b::base+$E7
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_26+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_27+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_28+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	.byte	chr_pr_sidea_b::base+$01
	.byte	chr_pr_sidea_b::base+$02
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_29+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	.byte	chr_pr_sidea_b::base+$11
	.byte	chr_pr_sidea_b::base+$12
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$00
	.byte	NMI_REPEAT|10, PPU_BG_COLOR_LINE_0_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$0A
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$0E
	.byte	NMI_REPEAT|4, PPU_BG_COLOR_LINE_0_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$12
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_3)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_1)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$20
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_1)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_3)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_1)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$38
	.byte	NMI_REPEAT|8, ((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
	.export dlist_load_screen_c
dlist_load_screen_c:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_8
	.byte	NMI_REPEAT|16, chr_pr_sidea_c::base+$FE

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$2B
	.byte	chr_pr_sidea_c::base+$2C
	.byte	chr_pr_sidea_c::base+$2D
	.byte	chr_pr_sidea_c::base+$2E
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$4F
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_17
	.byte	NMI_REPEAT|7, chr_pr_sidea_c::base+$FE

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$2F
	.byte	chr_pr_sidea_c::base+$3B
	.byte	chr_pr_sidea_c::blank
	.byte	chr_pr_sidea_c::base+$3C
	.byte	chr_pr_sidea_c::base+$3D
	.byte	chr_pr_sidea_c::base+$50
	.byte	chr_pr_sidea_c::base+$51
	.byte	chr_pr_sidea_c::base+$52
	.byte	chr_pr_sidea_c::base+$53
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$FC
	.byte	chr_pr_sidea_c::base+$FC
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$FE
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$3E
	.byte	chr_pr_sidea_c::base+$3F
	.byte	chr_pr_sidea_c::blank
	.byte	chr_pr_sidea_c::blank
	.byte	chr_pr_sidea_c::base+$40
	.byte	chr_pr_sidea_c::base+$54
	.byte	chr_pr_sidea_c::base+$55
	.byte	chr_pr_sidea_c::base+$56
	.byte	chr_pr_sidea_c::base+$57
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$FC
	.byte	chr_pr_sidea_c::base+$FC
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$FE
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$41
	.byte	chr_pr_sidea_c::base+$42
	.byte	chr_pr_sidea_c::base+$43
	.byte	chr_pr_sidea_c::blank
	.byte	chr_pr_sidea_c::base+$44
	.byte	chr_pr_sidea_c::base+$58
	.byte	chr_pr_sidea_c::base+$59
	.byte	chr_pr_sidea_c::base+$5A
	.byte	chr_pr_sidea_c::base+$57
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$FC
	.byte	chr_pr_sidea_c::base+$FC
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$FE
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$45
	.byte	chr_pr_sidea_c::base+$46
	.byte	chr_pr_sidea_c::base+$47
	.byte	chr_pr_sidea_c::blank
	.byte	chr_pr_sidea_c::base+$49
	.byte	chr_pr_sidea_c::base+$4A
	.byte	chr_pr_sidea_c::base+$5B
	.byte	chr_pr_sidea_c::base+$5C
	.byte	chr_pr_sidea_c::base+$57
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$FC
	.byte	chr_pr_sidea_c::base+$FC
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$FE
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$4B
	.byte	chr_pr_sidea_c::base+$4C
	.byte	chr_pr_sidea_c::base+$4D
	.byte	chr_pr_sidea_c::base+$4E
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$5D
	.byte	chr_pr_sidea_c::base+$5E
	.byte	chr_pr_sidea_c::base+$5F
	.byte	chr_pr_sidea_c::base+$60
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_18
	.byte	NMI_REPEAT|6, chr_pr_sidea_c::base+$FE

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$61
	.byte	chr_pr_sidea_c::base+$62
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$74
	.byte	chr_pr_sidea_c::base+$96
	.byte	chr_pr_sidea_c::base+$7D
	.byte	chr_pr_sidea_c::base+$81
	.byte	chr_pr_sidea_c::base+$85
	.byte	chr_pr_sidea_c::base+$88
	.byte	chr_pr_sidea_c::base+$8C
	.byte	chr_pr_sidea_c::base+$90
	.byte	chr_pr_sidea_c::base+$FE
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$63
	.byte	chr_pr_sidea_c::base+$64
	.byte	chr_pr_sidea_c::base+$65
	.byte	chr_pr_sidea_c::base+$66
	.byte	chr_pr_sidea_c::base+$72
	.byte	chr_pr_sidea_c::base+$73
	.byte	chr_pr_sidea_c::base+$75
	.byte	chr_pr_sidea_c::base+$7A
	.byte	chr_pr_sidea_c::base+$7E
	.byte	chr_pr_sidea_c::base+$82
	.byte	chr_pr_sidea_c::base+$86
	.byte	chr_pr_sidea_c::base+$89
	.byte	chr_pr_sidea_c::base+$8D
	.byte	chr_pr_sidea_c::base+$91
	.byte	chr_pr_sidea_c::base+$FE
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$67
	.byte	chr_pr_sidea_c::base+$68
	.byte	chr_pr_sidea_c::base+$69
	.byte	chr_pr_sidea_c::base+$6A
	.byte	chr_pr_sidea_c::base+$6B
	.byte	chr_pr_sidea_c::base+$76
	.byte	chr_pr_sidea_c::base+$77
	.byte	chr_pr_sidea_c::base+$7B
	.byte	chr_pr_sidea_c::base+$7F
	.byte	chr_pr_sidea_c::base+$83
	.byte	chr_pr_sidea_c::base+$87
	.byte	chr_pr_sidea_c::base+$8A
	.byte	chr_pr_sidea_c::base+$8E
	.byte	chr_pr_sidea_c::base+$92
	.byte	chr_pr_sidea_c::base+$00
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$6C
	.byte	chr_pr_sidea_c::base+$6D
	.byte	chr_pr_sidea_c::base+$6E
	.byte	chr_pr_sidea_c::base+$6F
	.byte	chr_pr_sidea_c::base+$94
	.byte	chr_pr_sidea_c::base+$78
	.byte	chr_pr_sidea_c::base+$79
	.byte	chr_pr_sidea_c::base+$7C
	.byte	chr_pr_sidea_c::base+$80
	.byte	chr_pr_sidea_c::base+$84
	.byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$8B
	.byte	chr_pr_sidea_c::base+$8F
	.byte	chr_pr_sidea_c::base+$93
	.byte	chr_pr_sidea_c::base+$01
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$70
	.byte	chr_pr_sidea_c::base+$71
	.byte	chr_pr_sidea_c::base+$02
	.byte	chr_pr_sidea_c::base+$03
	.byte	chr_pr_sidea_c::base+$04
	.byte	chr_pr_sidea_c::base+$05
	.byte	chr_pr_sidea_c::base+$06
	.byte	chr_pr_sidea_c::base+$07
	.byte	chr_pr_sidea_c::base+$08
	.byte	chr_pr_sidea_c::base+$09
	.byte	chr_pr_sidea_c::base+$0A
	.byte	chr_pr_sidea_c::base+$0F
	.byte	chr_pr_sidea_c::base+$10
	.byte	chr_pr_sidea_c::base+$11
	.byte	chr_pr_sidea_c::base+$12
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+$FE
	.byte	chr_pr_sidea_c::base+$13
	.byte	chr_pr_sidea_c::base+$14
	.byte	chr_pr_sidea_c::base+$15
	.byte	chr_pr_sidea_c::base+$16
	.byte	chr_pr_sidea_c::base+$17
	.byte	chr_pr_sidea_c::base+$18
	.byte	chr_pr_sidea_c::base+$19
	.byte	chr_pr_sidea_c::base+$1A
	.byte	chr_pr_sidea_c::base+$1F
	.byte	chr_pr_sidea_c::base+$9D
	.byte	chr_pr_sidea_c::base+$9E
	.byte	chr_pr_sidea_c::base+$22
	.byte	chr_pr_sidea_c::base+$23
	.byte	chr_pr_sidea_c::base+$24
	.byte	chr_pr_sidea_c::base+$25
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+$26
	.byte	chr_pr_sidea_c::base+$27
	.byte	chr_pr_sidea_c::base+$28
	.byte	chr_pr_sidea_c::base+$29
	.byte	chr_pr_sidea_c::base+$2A
	.byte	chr_pr_sidea_c::base+$30
	.byte	chr_pr_sidea_c::base+$31
	.byte	chr_pr_sidea_c::base+$32
	.byte	chr_pr_sidea_c::base+$33
	.byte	chr_pr_sidea_c::base+$34
	.byte	chr_pr_sidea_c::base+$9D
	.byte	chr_pr_sidea_c::base+$9E
	.byte	chr_pr_sidea_c::base+$37
	.byte	chr_pr_sidea_c::base+$38
	.byte	chr_pr_sidea_c::base+$39
	.byte	chr_pr_sidea_c::base+$3A
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+$A0
	.byte	chr_pr_sidea_c::base+$FD
	.byte	chr_pr_sidea_c::base+$A1
	.byte	chr_pr_sidea_c::base+$A2
	.byte	chr_pr_sidea_c::base+$9B
	.byte	chr_pr_sidea_c::base+$9C
	.byte	chr_pr_sidea_c::base+$97
	.byte	chr_pr_sidea_c::base+$98
	.byte	chr_pr_sidea_c::base+$A4
	.byte	chr_pr_sidea_c::base+$A5
	.byte	chr_pr_sidea_c::base+$9B
	.byte	chr_pr_sidea_c::base+$9C
	.byte	chr_pr_sidea_c::base+$AA
	.byte	chr_pr_sidea_c::base+$AB
	.byte	chr_pr_sidea_c::base+$AC
	.byte	chr_pr_sidea_c::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+$FD
	.byte	chr_pr_sidea_c::base+$AD
	.byte	chr_pr_sidea_c::base+$AE
	.byte	chr_pr_sidea_c::base+$9E
	.byte	chr_pr_sidea_c::base+$9D
	.byte	chr_pr_sidea_c::base+$9E
	.byte	chr_pr_sidea_c::base+$99
	.byte	chr_pr_sidea_c::base+$9A
	.byte	chr_pr_sidea_c::base+$B4
	.byte	chr_pr_sidea_c::base+$B5
	.byte	chr_pr_sidea_c::base+$B6
	.byte	chr_pr_sidea_c::base+$B7
	.byte	chr_pr_sidea_c::base+$B8
	.byte	chr_pr_sidea_c::base+$B9
	.byte	chr_pr_sidea_c::blank
	.byte	chr_pr_sidea_c::blank
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+$FD
	.byte	chr_pr_sidea_c::base+$C0
	.byte	chr_pr_sidea_c::base+$9B
	.byte	chr_pr_sidea_c::base+$9C
	.byte	chr_pr_sidea_c::base+$97
	.byte	chr_pr_sidea_c::base+$98
	.byte	chr_pr_sidea_c::base+$9B
	.byte	chr_pr_sidea_c::base+$9C
	.byte	chr_pr_sidea_c::base+$9B
	.byte	chr_pr_sidea_c::base+$E1
	.byte	chr_pr_sidea_c::base+$D2
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_19
	.byte	NMI_REPEAT|4, chr_pr_sidea_c::blank

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_23
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+$E2
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+$D1
	.byte	chr_pr_sidea_c::base+$D0
	.byte	chr_pr_sidea_c::base+$9D
	.byte	chr_pr_sidea_c::base+$9E
	.byte	chr_pr_sidea_c::base+$99
	.byte	chr_pr_sidea_c::base+$9A
	.byte	chr_pr_sidea_c::base+$9D
	.byte	chr_pr_sidea_c::base+$9E
	.byte	chr_pr_sidea_c::base+$9D
	.byte	chr_pr_sidea_c::base+$9E
	.byte	chr_pr_sidea_c::base+$9D
	.byte	chr_pr_sidea_c::base+$E3
	.byte	chr_pr_sidea_c::base+$E4
	.byte	chr_pr_sidea_c::base+$E5
	.byte	chr_pr_sidea_c::base+$E6
	.byte	chr_pr_sidea_c::base+$E7
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+$C1
	.byte	chr_pr_sidea_c::base+$E0
	.byte	chr_pr_sidea_c::base+$97
	.byte	chr_pr_sidea_c::base+$98
	.byte	chr_pr_sidea_c::base+$9B
	.byte	chr_pr_sidea_c::base+$9C
	.byte	chr_pr_sidea_c::base+$97
	.byte	chr_pr_sidea_c::base+$98
	.byte	chr_pr_sidea_c::base+$9B
	.byte	chr_pr_sidea_c::base+$9C
	.byte	chr_pr_sidea_c::base+$97
	.byte	chr_pr_sidea_c::base+$98
	.byte	chr_pr_sidea_c::base+$9B
	.byte	chr_pr_sidea_c::base+$9C
	.byte	chr_pr_sidea_c::base+$97
	.byte	chr_pr_sidea_c::base+$98
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_8
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+$FD
	.byte	chr_pr_sidea_c::base+$F0
	.byte	chr_pr_sidea_c::base+$99
	.byte	chr_pr_sidea_c::base+$9A
	.byte	chr_pr_sidea_c::base+$9D
	.byte	chr_pr_sidea_c::base+$9E
	.byte	chr_pr_sidea_c::base+$99
	.byte	chr_pr_sidea_c::base+$9A
	.byte	chr_pr_sidea_c::base+$9D
	.byte	chr_pr_sidea_c::base+$9E
	.byte	chr_pr_sidea_c::base+$99
	.byte	chr_pr_sidea_c::base+$9A
	.byte	chr_pr_sidea_c::base+$9D
	.byte	chr_pr_sidea_c::base+$9E
	.byte	chr_pr_sidea_c::base+$99
	.byte	chr_pr_sidea_c::base+$9A
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$00
	.byte	NMI_REPEAT|13, PPU_BG_COLOR_LINE_2_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$0D
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$0E
	.byte	NMI_REPEAT|7, PPU_BG_COLOR_LINE_2_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$15
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$16
	.byte	NMI_REPEAT|10, PPU_BG_COLOR_LINE_2_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$20
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	:

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$26
	.byte	NMI_REPEAT|4, PPU_BG_COLOR_LINE_3_ALL

	.dbyt	PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$2A
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_3)
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	:

	.dbyt	PPU_VRAM_BG4+PPU_VRAM_BG_ATTR+$30
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	PPU_BG_COLOR_LINE_3_ALL
	:

	.dbyt	PPU_VRAM_BG4+PPU_VRAM_BG_ATTR+$38
	.byte	NMI_REPEAT|8, ((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)

	.byte	NMI_LIST_END_FDS
