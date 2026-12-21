.include	"sys/ppu.i"

.include	"const.i"
.include	"chr_ext.i"
.include	"charmap.titl.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; dlist_flip_b_side - B-side flip display list
	.export	dlist_flip_b_side
dlist_flip_b_side:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_20
	.byte	(:++)-(:+)
	: .byte	chr_title_bg::dakuten_lo
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_10
	.byte	(:++)-(:+)
	: .byte	'B'
	.byte	chr_title_bg::hira_me
	.byte	chr_title_bg::hira_n
	.byte	chr_title_bg::hira_wo
	.byte	chr_title_bg::hira_se
	.byte	chr_title_bg::hira_tsu_sm
	.byte	chr_title_bg::hira_to
	.byte	chr_title_bg::hira_shi
	.byte	chr_title_bg::hira_te
	.byte	chr_title_bg::hira_ku
	.byte	chr_title_bg::hira_ta
	.byte	chr_title_bg::hira_sa
	.byte	chr_title_bg::hira_i
	:

	.byte	NMI_LIST_END_FDS
