.include	"sys/ppu.i"

.include	"const.i"

; ----------------------------------------------------------------------
; dlist_platform_attr_base - shared platform background attributes
	.export	dlist_platform_attr_base
dlist_platform_attr_base:
	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$00)
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_1_ALL
	.byte	PPU_BG_COLOR_LINE_1_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_1_ALL
	.byte	PPU_BG_COLOR_LINE_1_ALL
	:

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$30)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	((PPU_BG_COLOR_LINE_3<<6)|(PPU_BG_COLOR_LINE_3<<4)|(PPU_BG_COLOR_LINE_1<<2)|PPU_BG_COLOR_LINE_1)
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	:

	.byte	NMI_LIST_END
; ----------------------------------------------------------------------
; dlist_platform_attr_00_04 - platform 00 and 04 background attributes
	.export	dlist_platform_attr_00_04
dlist_platform_attr_00_04:
	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$10)
	.byte	NMI_REPEAT|24, PPU_BG_COLOR_LINE_0_ALL

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$28)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	:

	.byte	NMI_LIST_END
; ----------------------------------------------------------------------
; dlist_platform_attr_01_03 - platform 01 and 03 background attributes
	.export	dlist_platform_attr_01_03
dlist_platform_attr_01_03:
	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$10)
	.byte	NMI_REPEAT|24, PPU_BG_COLOR_LINE_2_ALL

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$28)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	PPU_BG_COLOR_LINE_2_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_2)
	:

	.byte	NMI_LIST_END
; ----------------------------------------------------------------------
; dlist_platform_attr_02 - platform 02 background attributes
	.export	dlist_platform_attr_02
dlist_platform_attr_02:
	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$10)
	.byte	NMI_REPEAT|24, PPU_BG_COLOR_LINE_3_ALL

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$28)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	PPU_BG_COLOR_LINE_3_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_3<<2)|PPU_BG_COLOR_LINE_3)
	:

	.byte	NMI_LIST_END
