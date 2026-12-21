.include	"sys/ppu.i"

.include	"const.i"
.include	"charmap.i"
.include	"chr.i"

.linecont	+

; ----------------------------------------------------------------------
; dlist_phase - phase markers for HUD
	.export	dlist_phase, dlist_phase_end
dlist_phase:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_12)
	.byte	(:++)-(:+)
	: .byte	"PHASE   "
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_26+PPU_BG_COL_1)
	.byte	(:++)-(:+)
	: .byte	"P:  "
	:

	.byte	NMI_LIST_END
dlist_phase_end:
; ----------------------------------------------------------------------
; dlist_bonus - bonus text and box
	.export	dlist_bonus, dlist_bonus_score
dlist_bonus:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_9)
	.byte	(:++)-(:+)
	: .byte	"TEST YOUR SKILL"
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_13)
	.byte	(:++)-(:+)
	: .byte	chr_bg::dialog+0
	.byte	chr_bg::dialog+1
	.byte	chr_bg::dialog+1
	.byte	chr_bg::dialog+1
	.byte	chr_bg::dialog+1
	.byte	chr_bg::dialog+2
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_13)
	.byte	(:++)-(:+)
	: .byte	chr_bg::dialog+3

dlist_bonus_score:
	.byte	"20", chr_bg::period_b, "0"
	.byte	chr_bg::dialog+4
	:

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_13)
	.byte	(:++)-(:+)
	: .byte	chr_bg::dialog+5
	.byte	chr_bg::dialog+6
	.byte	chr_bg::dialog+6
	.byte	chr_bg::dialog+6
	.byte	chr_bg::dialog+6
	.byte	chr_bg::dialog+7
	:

	.byte	NMI_LIST_END
; ----------------------------------------------------------------------
	.export	dlist_slipice_frame_a_a
dlist_slipice_frame_a_a:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_14)
	.byte	NMI_REPEAT|4, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$1B)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	:

	.byte	NMI_LIST_END
; ----------------------------------------------------------------------
	.export	dlist_slipice_frame_a_b
dlist_slipice_frame_a_b:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_12)
	.byte	NMI_REPEAT|2, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_18)
	.byte	NMI_REPEAT|2, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$1B)
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	:

	.byte	NMI_LIST_END
; ----------------------------------------------------------------------
	.export	dlist_slipice_frame_a_c
dlist_slipice_frame_a_c:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_10)
	.byte	NMI_REPEAT|2, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_20)
	.byte	NMI_REPEAT|2, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$1A)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_2<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_2<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	:

	.byte	NMI_LIST_END
; ----------------------------------------------------------------------
	.export	dlist_slipice_frame_a_d
dlist_slipice_frame_a_d:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_8)
	.byte	NMI_REPEAT|2, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_22)
	.byte	NMI_REPEAT|2, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$1A)
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	:

	.byte	NMI_LIST_END
; ----------------------------------------------------------------------
.if	.defined(CLS)
	.export	dlist_slipice_frame_cls_a
dlist_slipice_frame_cls_a:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_14)
	.byte	NMI_REPEAT|4, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$23)
	.byte	(:++)-(:+)
	:	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	:

	.byte	NMI_LIST_END
.endif	; CLS
; ----------------------------------------------------------------------
.if	.defined(CLS)
	.export	dlist_slipice_frame_cls_b
dlist_slipice_frame_cls_b:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_12)
	.byte	NMI_REPEAT|2, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_18)
	.byte	NMI_REPEAT|2, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$23)
	.byte	(:++)-(:+)
	:	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	:

	.byte	NMI_LIST_END
.endif	; CLS
; ----------------------------------------------------------------------
.if	.defined(CLS)
	.export	dlist_slipice_frame_cls_c
dlist_slipice_frame_cls_c:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_10)
	.byte	NMI_REPEAT|2, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_20)
	.byte	NMI_REPEAT|2, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$22)
	.byte	(:++)-(:+)
	:	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_2)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	:

	.byte	NMI_LIST_END
.endif	; CLS
; ----------------------------------------------------------------------
.if	.defined(CLS)
	.export	dlist_slipice_frame_cls_d
dlist_slipice_frame_cls_d:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_8)
	.byte	NMI_REPEAT|2, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_22)
	.byte	NMI_REPEAT|2, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$22)
	.byte	(:++)-(:+)
	:	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	:

	.byte	NMI_LIST_END
.endif	; CLS
; ----------------------------------------------------------------------
	.export	dlist_slipice_frame_b_a
dlist_slipice_frame_b_a:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_4)
	.byte	NMI_REPEAT|4, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$29)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	:

	.byte	NMI_LIST_END
; ----------------------------------------------------------------------
	.export	dlist_slipice_frame_b_b
dlist_slipice_frame_b_b:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_2)
	.byte	NMI_REPEAT|2, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_8)
	.byte	NMI_REPEAT|2, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$28)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_2)
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	:

	.byte	NMI_LIST_END
; ----------------------------------------------------------------------
	.export	dlist_slipice_frame_b_c
dlist_slipice_frame_b_c:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_0)
	.byte	NMI_REPEAT|2, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_10)
	.byte	NMI_REPEAT|2, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$28)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	:

	.byte	NMI_LIST_END
; ----------------------------------------------------------------------
	.export	dlist_slipice_frame_c_a
dlist_slipice_frame_c_a:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_24)
	.byte	NMI_REPEAT|4, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$2E)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	:

	.byte	NMI_LIST_END
; ----------------------------------------------------------------------
	.export	dlist_slipice_frame_c_b
dlist_slipice_frame_c_b:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_22)
	.byte	NMI_REPEAT|2, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_28)
	.byte	NMI_REPEAT|2, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$2D)
	.byte	(:++)-(:+)
	: .byte	((PPU_BG_COLOR_LINE_0<<6)|(PPU_BG_COLOR_LINE_0<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_2)
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_2<<2)|PPU_BG_COLOR_LINE_0)
	:

	.byte	NMI_LIST_END
; ----------------------------------------------------------------------
	.export	dlist_slipice_frame_c_c
dlist_slipice_frame_c_c:
	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_20)
	.byte	NMI_REPEAT|2, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_30)
	.byte	NMI_REPEAT|2, chr_bg::platform+5

	.dbyt	(PPU_VRAM_BG1+PPU_VRAM_BG_ATTR+$2D)
	.byte	(:++)-(:+)
	: .byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	PPU_BG_COLOR_LINE_0_ALL
	.byte	((PPU_BG_COLOR_LINE_1<<6)|(PPU_BG_COLOR_LINE_1<<4)|(PPU_BG_COLOR_LINE_0<<2)|PPU_BG_COLOR_LINE_0)
	:

	.byte	NMI_LIST_END
