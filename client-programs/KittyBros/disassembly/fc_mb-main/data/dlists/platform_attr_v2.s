.include	"sys/ppu.i"

.include	"const.i"

	.export	dlist_platform_attr_v2
dlist_platform_attr_v2:
	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$10)
	.byte	NMI_REPEAT|8, PPU_BG_COLOR_LINE_0_ALL

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$18)
	.byte	NMI_REPEAT|16, PPU_BG_COLOR_LINE_2_ALL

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
