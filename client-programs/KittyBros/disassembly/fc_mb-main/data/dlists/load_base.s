.include	"sys/ppu.i"

.include	"const.i"
.include	"chr_ext.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
	.export	dlist_load_a_flip_f_2
dlist_load_a_flip_f_2:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_6
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_d+0
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_7
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	:

	.byte	NMI_LIST_END_FDS
; ----------------
	.export	dlist_load_a_flip_f_3
dlist_load_a_flip_f_3:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_3
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_4
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_5
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	.byte	chr_pr_sidea_a::sign_flip_f+1
	.byte	chr_pr_sidea_a::sign_flip_f+0
	:

	.byte	NMI_LIST_END_FDS
; ----------------
	.export	dlist_load_a_flip_a_2
dlist_load_a_flip_a_2:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_6
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_7
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	:

	.byte	NMI_LIST_END_FDS
; ----------------
	.export	dlist_load_a_flip_a_3
dlist_load_a_flip_a_3:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_3
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_4
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_5
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	.byte	chr_pr_sidea_a::sign_flip_a+1
	.byte	chr_pr_sidea_a::sign_flip_a+0
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
	.export	dlist_load_a_flip_b_2
dlist_load_a_flip_b_2:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_6
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_7
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	:

	.byte	NMI_LIST_END_FDS
; ----------------
	.export	dlist_load_a_flip_b_3
dlist_load_a_flip_b_3:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_3
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_4
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_5
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	.byte	chr_pr_sidea_a::sign_flip_b+1
	.byte	chr_pr_sidea_a::sign_flip_b+0
	:

	.byte	NMI_LIST_END_FDS
; ----------------
	.export	dlist_load_a_flip_c_lo
dlist_load_a_flip_c_lo:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_6
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::sign_flip_c+0
	.byte	chr_pr_sidea_a::sign_flip_c+0
	.byte	chr_pr_sidea_a::sign_flip_c+1
	.byte	chr_pr_sidea_a::sign_flip_c+1
	.byte	chr_pr_sidea_a::sign_flip_c+1
	.byte	chr_pr_sidea_a::sign_flip_c+1
	.byte	chr_pr_sidea_a::sign_flip_c+1
	.byte	chr_pr_sidea_a::sign_flip_c+1
	.byte	chr_pr_sidea_a::sign_flip_c+1
	.byte	chr_pr_sidea_a::sign_flip_c+0
	.byte	chr_pr_sidea_a::sign_flip_c+0
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_7
	.byte	NMI_INC_ROW|NMI_REPEAT|11, chr_pr_sidea_a::sign_flip_c+0

	.byte	NMI_LIST_END_FDS
; ----------------
	.export	dlist_load_a_flip_c_hi
dlist_load_a_flip_c_hi:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_3
	.byte	NMI_INC_ROW|NMI_REPEAT|11, chr_pr_sidea_a::sign_flip_c+0

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_4
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::sign_flip_c+0
	.byte	chr_pr_sidea_a::sign_flip_c+0
	.byte	chr_pr_sidea_a::sign_flip_c+1
	.byte	chr_pr_sidea_a::sign_flip_c+1
	.byte	chr_pr_sidea_a::sign_flip_c+1
	.byte	chr_pr_sidea_a::sign_flip_c+1
	.byte	chr_pr_sidea_a::sign_flip_c+1
	.byte	chr_pr_sidea_a::sign_flip_c+0
	.byte	chr_pr_sidea_a::sign_flip_c+0
	.byte	chr_pr_sidea_a::sign_flip_c+0
	.byte	chr_pr_sidea_a::sign_flip_c+0
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_5
	.byte	NMI_INC_ROW|NMI_REPEAT|11, chr_pr_sidea_a::sign_flip_c+0

	.byte	NMI_LIST_END_FDS
; ----------------
	.export	dlist_load_a_sign_a
dlist_load_a_sign_a:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_6
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::sign_nw
	.byte	chr_pr_sidea_a::sign_nw
	.byte	chr_pr_sidea_a::kata_ma
	.byte	chr_pr_sidea_a::kata_ri
	.byte	chr_pr_sidea_a::kata_o
	.byte	chr_pr_sidea_a::kata_ka
	.byte	chr_pr_sidea_a::kata_re
	.byte	chr_pr_sidea_a::kana_dash
	.byte	chr_pr_sidea_a::hira_mo
	.byte	chr_pr_sidea_a::sign_nw
	.byte	chr_pr_sidea_a::sign_nw
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_7
	.byte	NMI_INC_ROW|NMI_REPEAT|11, chr_pr_sidea_a::sign_nw

	.byte	NMI_LIST_END_FDS
; ----------------
	.export	dlist_load_a_sign_b, dlist_load_null
dlist_load_a_sign_b:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_3
	.byte	NMI_INC_ROW|NMI_REPEAT|11, chr_pr_sidea_a::sign_nw

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_4
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_a::sign_nw
	.byte	chr_pr_sidea_a::sign_nw
	.byte	chr_pr_sidea_a::kata_yo
	.byte	chr_pr_sidea_a::kata_ro
	.byte	chr_pr_sidea_a::kata_shi
	.byte	chr_pr_sidea_a::kata_ku
	.byte	chr_pr_sidea_a::exclam
	.byte	chr_pr_sidea_a::sign_nw
	.byte	chr_pr_sidea_a::sign_nw
	.byte	chr_pr_sidea_a::sign_nw
	.byte	chr_pr_sidea_a::sign_nw
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_5
	.byte	NMI_INC_ROW|NMI_REPEAT|11, chr_pr_sidea_a::sign_nw

dlist_load_null:	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
	.export	dlist_load_c_dash
dlist_load_c_dash:
	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_24+PPU_BG_COL_6
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::dash+0
	:

	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_24+PPU_BG_COL_7
	.byte	NMI_REPEAT|18, chr_pr_sidea_c::dash+1

	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_24+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::dash+2
	:

	.byte	NMI_LIST_END_FDS
; ----------------
	.export	dlist_load_c_coin, dlist_name_null
dlist_load_c_coin:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_20
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_c::coin_a+0
	.byte	chr_pr_sidea_c::coin_b+0
	.byte	chr_pr_sidea_c::coin_b+2
	.byte	chr_pr_sidea_c::coin_c+0
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_21
	.byte	NMI_INC_ROW|((:++)-(:+))
	: .byte	chr_pr_sidea_c::coin_a+1
	.byte	chr_pr_sidea_c::coin_b+1
	.byte	chr_pr_sidea_c::coin_b+3
	.byte	chr_pr_sidea_c::coin_c+1
	:

dlist_name_null:	.byte	NMI_LIST_END_FDS
