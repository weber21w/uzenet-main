.include	"sys/ppu.i"

.include	"const.i"
.include	"chr_ext.i"

.linecont	+

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
	.export	dlist_load_b_blossom_a
dlist_load_b_blossom_a:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_4
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::blossom_a+0
	.byte	chr_pr_sidea_b::blossom_a+1
	.byte	chr_pr_sidea_b::blossom_a+2
	:

	.export	dlist_load_b_blossom_b
dlist_load_b_blossom_b:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_4
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::blossom_b+0
	.byte	chr_pr_sidea_b::blossom_b+1
	.byte	chr_pr_sidea_b::blossom_b+2
	:

	.export	dlist_load_a_blossom_c
dlist_load_a_blossom_c:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_4
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_b::blossom_c+0
	.byte	chr_pr_sidea_b::blossom_c+1
	.byte	chr_pr_sidea_b::blossom_c+2
	:

	.byte	NMI_LIST_END_FDS
