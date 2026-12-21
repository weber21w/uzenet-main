.include	"sys/ppu.i"
.include	"sys/palette.i"

.include	"const.i"

.linecont	+

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
	.export	nmi_addrs_pal_kt
	.export	nmi_addrs_pal_kt_a
	.export	nmi_addrs_pal_kt_b
	.export	nmi_addrs_pal_kt_c
	.export	nmi_addrs_pal_kt_d
	.export	nmi_addrs_pal_kt_e
	.export	nmi_addrs_pal_kt_f
	.export	nmi_addrs_pal_kt_g
	.export	nmi_addrs_pal_kt_h
	.export	nmi_addrs_pal_kt_i
	.export	nmi_addrs_pal_kt_j
	.export	nmi_addrs_pal_kt_k
	.export	nmi_addrs_pal_kt_l
	.export	nmi_addrs_pal_kt_m
	.export	nmi_addrs_pal_kt_n
	.export	nmi_addrs_pal_kt_o
	.export	nmi_addrs_pal_kt_p
nmi_addrs_pal_kt:
nmi_addrs_pal_kt_a:	.addr	nmi_palette_kt_a
nmi_addrs_pal_kt_b:	.addr	nmi_palette_kt_b
nmi_addrs_pal_kt_c:	.addr	nmi_palette_kt_c
nmi_addrs_pal_kt_d:	.addr	nmi_palette_kt_d
nmi_addrs_pal_kt_e:	.addr	nmi_palette_kt_e
nmi_addrs_pal_kt_f:	.addr	nmi_palette_kt_f
nmi_addrs_pal_kt_g:	.addr	nmi_palette_kt_g
nmi_addrs_pal_kt_h:	.addr	nmi_palette_kt_h
nmi_addrs_pal_kt_i:	.addr	nmi_palette_kt_i
nmi_addrs_pal_kt_j:	.addr	nmi_palette_kt_j
nmi_addrs_pal_kt_k:	.addr	nmi_palette_kt_k
nmi_addrs_pal_kt_l:	.addr	nmi_palette_kt_l
nmi_addrs_pal_kt_m:	.addr	nmi_palette_kt_m
nmi_addrs_pal_kt_n:	.addr	nmi_palette_kt_n
nmi_addrs_pal_kt_o:	.addr	nmi_palette_kt_o
nmi_addrs_pal_kt_p:	.addr	nmi_palette_kt_p
nmi_addrs_pal_kt_end:
	.assert	(((nmi_addrs_pal_kt_end-nmi_addrs_pal_kt)/WORD_SIZE)=(game_palette_reqs_kt::count))\
	,error\
	,"nmi_addrs_pal_kt mis-sized"
; ----------------------------------------------------------------------
nmi_palette_kt_a:
	.dbyt	PPU_VRAM_COLOR
	.byte	(:++)-(:+)
	: .byte	PPU_COLOR_CYAN3, PPU_COLOR_ORANGE3, PPU_COLOR_PITCH0, PPU_COLOR_RED1
	.byte	PPU_COLOR_CYAN3, PPU_COLOR_PITCH0, PPU_COLOR_RED2, PPU_COLOR_BLUE1
	.byte	PPU_COLOR_CYAN3, PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_RED2
	.byte	PPU_COLOR_CYAN3, PPU_COLOR_RED2, PPU_COLOR_RED1, PPU_COLOR_PITCH0
	.byte	PPU_COLOR_CYAN3, PPU_COLOR_PITCH0, PPU_COLOR_ORANGE3, PPU_COLOR_RED1
	.byte	PPU_COLOR_CYAN3, PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_BLUE1
	.byte	PPU_COLOR_CYAN3, PPU_COLOR_RED1, PPU_COLOR_ORANGE2, PPU_COLOR_BLUE1
	.byte	PPU_COLOR_CYAN3, PPU_COLOR_GREY3, PPU_COLOR_RED2, PPU_COLOR_YGREEN0
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
nmi_palette_kt_b:
	.dbyt	PPU_VRAM_COLOR
	.byte	(:++)-(:+)
	: .byte	PPU_COLOR_CYAN3, PPU_COLOR_MAGENTA3, PPU_COLOR_YGREEN1, PPU_COLOR_ROSE0
	.byte	PPU_COLOR_CYAN3, PPU_COLOR_PITCH0, PPU_COLOR_YELLOW3, PPU_COLOR_YGREEN1
	.byte	PPU_COLOR_CYAN3, PPU_COLOR_PITCH0, PPU_COLOR_YELLOW3, PPU_COLOR_RED1
	.byte	PPU_COLOR_CYAN3, PPU_COLOR_PITCH0, PPU_COLOR_RED1, PPU_COLOR_YGREEN1
	.byte	PPU_COLOR_CYAN3, PPU_COLOR_PITCH0, PPU_COLOR_ROSE2, PPU_COLOR_RED2
	.byte	PPU_COLOR_CYAN3, PPU_COLOR_PITCH0, PPU_COLOR_GREY1, PPU_COLOR_BLUE1
	.byte	PPU_COLOR_CYAN3, PPU_COLOR_RED1, PPU_COLOR_ORANGE2, PPU_COLOR_BLUE1
	.byte	PPU_COLOR_CYAN3, PPU_COLOR_GREY3, PPU_COLOR_RED2, PPU_COLOR_YGREEN0
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
nmi_palette_kt_c:
	.dbyt	PPU_VRAM_COLOR
	.byte	(:++)-(:+)
	: .byte	PPU_COLOR_PITCH0, PPU_COLOR_RED1, PPU_COLOR_GREY3, PPU_COLOR_YGREEN2
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_RED1, PPU_COLOR_GREY3, PPU_COLOR_ORANGE2
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_YGREEN2, PPU_COLOR_GREY3, PPU_COLOR_ORANGE3
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_ROSE2, PPU_COLOR_YGREEN2, PPU_COLOR_ORANGE3
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_RED1, PPU_COLOR_GREY3, PPU_COLOR_ORANGE2
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_BLUE1
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_RED1, PPU_COLOR_ORANGE2, PPU_COLOR_BLUE1
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_RED2, PPU_COLOR_YGREEN0
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
nmi_palette_kt_d:
	.dbyt	PPU_VRAM_COLOR
	.byte	(:++)-(:+)
	: .byte	PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_RED1, PPU_COLOR_PITCH0
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_ROSE1, PPU_COLOR_BLUE2
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_GREY3 ,PPU_COLOR_PITCH0, PPU_COLOR_GREY1
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_PITCH0, PPU_COLOR_PITCH0, PPU_COLOR_PITCH0
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_BLUE1, PPU_COLOR_BLUE1, PPU_COLOR_BLUE1
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_RED1, PPU_COLOR_ORANGE2, PPU_COLOR_BLUE1
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_GREY1, PPU_COLOR_RED2, PPU_COLOR_YGREEN0
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_RED1, PPU_COLOR_RED1, PPU_COLOR_RED1
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
nmi_palette_kt_e:
	.dbyt	PPU_VRAM_COLOR
	.byte	(:++)-(:+)
	: .byte	PPU_COLOR_PITCH0, PPU_COLOR_PITCH0, PPU_COLOR_AZURE2, PPU_COLOR_GREY3
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_AZURE2, PPU_COLOR_BLUE1
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_GREEN2, PPU_COLOR_GREEN1
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_RED2, PPU_COLOR_PITCH0
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_RED1, PPU_COLOR_ORANGE2, PPU_COLOR_BLUE1
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_RED2, PPU_COLOR_YGREEN0
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_ORANGE2, PPU_COLOR_RED1
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
nmi_palette_kt_f:
	.dbyt	PPU_VRAM_COLOR
	.byte	(:++)-(:+)
	: .byte	PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_MAGENTA1, PPU_COLOR_PITCH0
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_RED2, PPU_COLOR_RED1, PPU_COLOR_PITCH0
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_YGREEN3, PPU_COLOR_YGREEN1, PPU_COLOR_AZURE2
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_RED2, PPU_COLOR_RED1, PPU_COLOR_AZURE2
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
nmi_palette_kt_g:
	.dbyt	PPU_VRAM_COLOR
	.byte	(:++)-(:+)
	: .byte	PPU_COLOR_PITCH0, PPU_COLOR_BLUE1, PPU_COLOR_AZURE2, PPU_COLOR_GREY3
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_YGREEN1, PPU_COLOR_GREEN2, PPU_COLOR_GREY3
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_PITCH0, PPU_COLOR_PITCH0, PPU_COLOR_ORANGE2
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_PITCH0, PPU_COLOR_PITCH0, PPU_COLOR_GREY3
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
nmi_palette_kt_h:
	.dbyt	PPU_VRAM_COLOR
	.byte	(:++)-(:+)
	: .byte	PPU_COLOR_PITCH0, PPU_COLOR_CYAN0, PPU_COLOR_AZURE2, PPU_COLOR_GREY3
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_CYAN0, PPU_COLOR_AZURE2, PPU_COLOR_GREY3
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_CYAN0, PPU_COLOR_AZURE2, PPU_COLOR_GREY3
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_CYAN0, PPU_COLOR_AZURE2, PPU_COLOR_GREY3
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_RED1, PPU_COLOR_ORANGE2, PPU_COLOR_BLUE1
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_RED1, PPU_COLOR_ORANGE2, PPU_COLOR_GREY3
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
nmi_palette_kt_i:
	.dbyt	PPU_VRAM_COLOR
	.byte	(:++)-(:+)
	: .byte	PPU_COLOR_PITCH0, PPU_COLOR_ROSE1, PPU_COLOR_GREY3, PPU_COLOR_BLUE1
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_GREEN2, PPU_COLOR_ROSE1, PPU_COLOR_GREY3
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_RED2, PPU_COLOR_GREY3, PPU_COLOR_PITCH0
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
nmi_palette_kt_j:
	.dbyt	PPU_VRAM_COLOR
	.byte	(:++)-(:+)
	: .byte	PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_ROSE1, PPU_COLOR_AZURE2
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_GREEN2, PPU_COLOR_ROSE1, PPU_COLOR_GREY3
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_YELLOW3, PPU_COLOR_GREY3, PPU_COLOR_AZURE0
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
nmi_palette_kt_k:
	.dbyt	PPU_VRAM_COLOR
	.byte	(:++)-(:+)
	: .byte	PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_RED1, PPU_COLOR_PITCH0
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_AZURE2, PPU_COLOR_BLUE1
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_GREEN1, PPU_COLOR_YELLOW3
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_RED2, PPU_COLOR_PITCH0
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_AZURE2, PPU_COLOR_RED1, PPU_COLOR_RED1
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
nmi_palette_kt_l:
	.dbyt	PPU_VRAM_COLOR
	.byte	(:++)-(:+)
	: .byte	PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_BLUE1, PPU_COLOR_PITCH0
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_RED1, PPU_COLOR_ORANGE2
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_PITCH0, PPU_COLOR_PITCH0, PPU_COLOR_GREY3
	.byte	PPU_COLOR_PITCH0, PPU_COLOR_RED2, PPU_COLOR_RED1, PPU_COLOR_PITCH0
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
nmi_palette_kt_o:
	.dbyt	PPU_VRAM_COLOR
	.byte	(:++)-(:+)
	: .byte	PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_YGREEN1, PPU_COLOR_PITCH0
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
nmi_palette_kt_m:
	.dbyt	PPU_VRAM_COLOR+(PPU_COLOR_LINE_SIZE*3)
	.byte	(:++)-(:+)
	: .byte	PPU_COLOR_PITCH0, PPU_COLOR_PITCH0, PPU_COLOR_YELLOW2 ,PPU_COLOR_GREY3
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
nmi_palette_kt_n:
	.dbyt	PPU_VRAM_COLOR+(PPU_COLOR_LINE_SIZE*3)
	.byte	(:++)-(:+)
	: .byte	PPU_COLOR_PITCH0, PPU_COLOR_YELLOW2, PPU_COLOR_GREY3, PPU_COLOR_PITCH0
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
nmi_palette_kt_p:
	.dbyt	PPU_VRAM_COLOR+(PPU_COLOR_LINE_SIZE*3)
	.byte	(:++)-(:+)
	: .byte	PPU_COLOR_PITCH0, PPU_COLOR_GREY3, PPU_COLOR_PITCH0, PPU_COLOR_YELLOW2
	:

	.byte	NMI_LIST_END_FDS
