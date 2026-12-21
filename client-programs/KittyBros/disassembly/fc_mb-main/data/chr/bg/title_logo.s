	.export	chr_bg_title_logo
	.export	chr_bg_blanked_title
chr_bg_title_logo:
chr_bg_blanked_title:
.if	!.defined(KT)
	.incbin	"../../chr_bg/tile_68.bin"
	.incbin	"../../chr_bg/tile_69.bin"
	.incbin	"../../chr_bg/tile_6A.bin"
	.incbin	"../../chr_bg/tile_6B.bin"
	.incbin	"../../chr_bg/tile_6C.bin"
	.incbin	"../../chr_bg/tile_6D.bin"
	.incbin	"../../chr_bg/tile_6E.bin"
	.incbin	"../../chr_bg/tile_6F.bin"
	.incbin	"../../chr_bg/tile_70.bin"
	.incbin	"../../chr_bg/tile_71.bin"
.else
	.incbin	"../../chr_bg_kt/tile_68.bin"
	.incbin	"../../chr_bg_kt/tile_69.bin"
	.incbin	"../../chr_bg_kt/tile_6A.bin"
	.incbin	"../../chr_bg_kt/tile_6B.bin"
	.incbin	"../../chr_bg_kt/tile_6C.bin"
	.incbin	"../../chr_bg_kt/tile_6D.bin"
	.incbin	"../../chr_bg_kt/tile_6E.bin"
	.incbin	"../../chr_bg_kt/tile_6F.bin"
	.incbin	"../../chr_bg_kt/tile_70.bin"
	.incbin	"../../chr_bg_kt/tile_71.bin"
.endif
	.incbin	"../../chr_bg/tile_72.bin"
	.incbin	"../../chr_bg/tile_73.bin"
; ----------------------------------
.if	!.defined(V2)
	.incbin	"../../chr_bg/tile_74.bin"
	.incbin	"../../chr_bg/tile_75.bin"
.else
	.incbin	"../../chr_bg_kt/tile_74.bin"
	.incbin	"../../chr_bg_kt/tile_75.bin"
.endif
; ----------------------------------
.if	!.defined(KT)
	.export	chr_bg_title_border
chr_bg_title_border:
	.incbin	"../../chr_bg/tile_76.bin"
	.incbin	"../../chr_bg/tile_77.bin"
	.incbin	"../../chr_bg/tile_78.bin"
	.incbin	"../../chr_bg/tile_79.bin"
	.incbin	"../../chr_bg/tile_7A.bin"
	.incbin	"../../chr_bg/tile_7B.bin"
	.incbin	"../../chr_bg/tile_7C.bin"
.else
	.export	chr_bg_kt_wait
chr_bg_kt_wait:
	.incbin	"../../chr_bg_kt/tile_76.bin"
	.incbin	"../../chr_bg_kt/tile_77.bin"
	.incbin	"../../chr_bg_kt/tile_78.bin"
	.incbin	"../../chr_bg_kt/tile_79.bin"
	.incbin	"../../chr_bg_kt/tile_7A.bin"
	.incbin	"../../chr_bg_kt/tile_7B.bin"
	.incbin	"../../chr_bg_kt/tile_7C.bin"
.endif

	.incbin	"../../chr_bg/tile_7D.bin"
	.incbin	"../../chr_bg/tile_7E.bin"
	.incbin	"../../chr_bg/tile_7F.bin"
	.incbin	"../../chr_bg/tile_80.bin"
	.incbin	"../../chr_bg/tile_81.bin"
	.incbin	"../../chr_bg/tile_82.bin"
	.incbin	"../../chr_bg/tile_83.bin"
	.incbin	"../../chr_bg/tile_84.bin"
	.incbin	"../../chr_bg/tile_85.bin"
	.incbin	"../../chr_bg/tile_86.bin"
	.incbin	"../../chr_bg/tile_87.bin"
	.incbin	"../../chr_bg/tile_88.bin"
	.incbin	"../../chr_bg/tile_89.bin"
; ----------------------------------
	.incbin	"../../chr_bg/tile_8A.bin"
	.incbin	"../../chr_bg/tile_8B.bin"
