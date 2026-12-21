.include	"sys/ppu.i"

.include	"const.i"

.linecont	+

.segment	"PR_SIDEA_CODE"

.if	.defined(OG_PAD)
	.res	1, $FF
.endif	; OG_PAD

; ----------------------------------------------------------------------
	.export	kt_scor_b
kt_scor_b:
	.res	96, NMI_LIST_END_FDS
kt_scor_b_end:
; ----------------
	.assert	(kt_scor_b=kt_scor)\
	,error\
	,"kt_scor_b mis-aligned"
	.assert	(kt_scor_b_end=kt_scor_end)\
	,error\
	,"kt_scor_b_end mis-aligned"
; ----------------------------------------------------------------------
	.export	chr_err_b
chr_err_b:
	.res	16*PPU_CHR_SIZE, $FF
chr_err_b_end:
; ----------------
	.assert	(chr_err_b=chr_err)\
	,error\
	,"chr_err_b mis-aligned"
	.assert	(chr_err_b_end=chr_err_end)\
	,error\
	,"chr_err_b_end mis-aligned"
