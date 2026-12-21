.include	"sys/ppu.i"
.include	"sys/palette.i"

.include	"const.i"

; ----------------------------------------------------------------------
; dlist_palette_game - gameplay palette
	.export	dlist_palette_game
dlist_palette_game:
	.dbyt	PPU_VRAM_COLOR
	.byte	(:++)-(:+)
	: .byte	PPU_COLOR_EMPTY, PPU_COLOR_RED1, PPU_COLOR_RED1, PPU_COLOR_RED1
	.byte	PPU_COLOR_EMPTY, PPU_COLOR_ORANGE2, PPU_COLOR_ORANGE2, PPU_COLOR_ORANGE2
	.byte	PPU_COLOR_EMPTY, PPU_COLOR_GREY3, PPU_COLOR_CYAN2, PPU_COLOR_BLUE1
	.byte	PPU_COLOR_EMPTY, PPU_COLOR_GREY3, PPU_COLOR_YGREEN2, PPU_COLOR_YGREEN1

	.byte	PPU_COLOR_EMPTY, PPU_COLOR_ROSE3, PPU_COLOR_ROSE3, PPU_COLOR_ROSE3
	:

	.byte	NMI_LIST_END
