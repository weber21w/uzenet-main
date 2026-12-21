.include	"sys/ppu.i"

	.export	chr_bg_pipes
chr_bg_pipes:
	.incbin	"../../chr_bg_kt/tile_39.bin"
	.incbin	"../../chr_bg_kt/tile_3A.bin"
	.incbin	"../../chr_bg_kt/tile_3B.bin"
	.incbin	"../../chr_bg_kt/tile_3C.bin"
	.incbin	"../../chr_bg_kt/tile_3D.bin"
	.incbin	"../../chr_bg_kt/tile_3E.bin"
	.incbin	"../../chr_bg_kt/tile_3F.bin"
	.incbin	"../../chr_bg_kt/tile_40.bin"
	.incbin	"../../chr_bg_kt/tile_41.bin"
	.incbin	"../../chr_bg_kt/tile_42.bin"
	.incbin	"../../chr_bg_kt/tile_43.bin"
	.incbin	"../../chr_bg_kt/tile_44.bin"
	.incbin	"../../chr_bg_kt/tile_45.bin"
	.incbin	"../../chr_bg_kt/tile_46.bin"
	.incbin	"../../chr_bg_kt/tile_47.bin"
	.incbin	"../../chr_bg_kt/tile_48.bin"
	.incbin	"../../chr_bg_kt/tile_49.bin"
	.incbin	"../../chr_bg_kt/tile_4A.bin"
	.incbin	"../../chr_bg_kt/tile_4B.bin"
	.incbin	"../../chr_bg_kt/tile_4C.bin"
	.incbin	"../../chr_bg_kt/tile_4D.bin"
	.incbin	"../../chr_bg_kt/tile_4E.bin"

	.if	.defined(KT)
		.res	PPU_CHR_SIZE, $FF
	.elseif	.defined(CLS)
		.res	PPU_CHR_SIZE, $00
	.endif

	.incbin	"../../chr_bg_kt/tile_50.bin"
	.incbin	"../../chr_bg_kt/tile_51.bin"
	.incbin	"../../chr_bg_kt/tile_52.bin"
	.incbin	"../../chr_bg_kt/tile_53.bin"
	.incbin	"../../chr_bg_kt/tile_54.bin"
	.incbin	"../../chr_bg_kt/tile_55.bin"
	.incbin	"../../chr_bg_kt/tile_56.bin"
	.incbin	"../../chr_bg_kt/tile_57.bin"
	.incbin	"../../chr_bg_kt/tile_58.bin"
	.incbin	"../../chr_bg_kt/tile_59.bin"
	.incbin	"../../chr_bg_kt/tile_5A.bin"
	.incbin	"../../chr_bg_kt/tile_5B.bin"
	.incbin	"../../chr_bg_kt/tile_5C.bin"
	.incbin	"../../chr_bg_kt/tile_5D.bin"
	.incbin	"../../chr_bg_kt/tile_5E.bin"
	.incbin	"../../chr_bg_kt/tile_5F.bin"
	.incbin	"../../chr_bg_kt/tile_60.bin"
	.incbin	"../../chr_bg_kt/tile_61.bin"
	.incbin	"../../chr_bg_kt/tile_62.bin"
	.incbin	"../../chr_bg_kt/tile_63.bin"
