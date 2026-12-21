.include	"sys/ppu.i"

; ----------------------------------------------------------------------
; platform_edge_nt - edge nametable addresses
	.export	platform_edge_nt
	.export	platform_edge_nt_a_end
	.export	platform_edge_nt_b_end
platform_edge_nt:
platform_edge_nt_a:
	.addr	(PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_13)
	.addr	(PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_23)
	.addr	(PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_3)
	.addr	(PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_11)
platform_edge_nt_a_end:
platform_edge_nt_b:
	.addr	(PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_18)
	.addr	(PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_8)
	.addr	(PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_28)
	.addr	(PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_20)
platform_edge_nt_b_end:
platform_edge_nt_end:
