.include	"sys/ppu.i"

.segment	"PRG_OWARI_2_CODE"

.if	.defined(OG_PAD)
	.res	4, 0
.endif	; OG_PAD

	.export chr_owari_ext
chr_owari_ext:
	.incbin	"./owari_ext/tile_00.bin"
	.incbin	"./owari_ext/tile_01.bin"
	.incbin	"./owari_ext/tile_02.bin"
	.incbin	"./owari_ext/tile_03.bin"
	.incbin	"./owari_ext/tile_04.bin"
	.incbin	"./owari_ext/tile_05.bin"
	.incbin	"./owari_ext/tile_06.bin"
	.incbin	"./owari_ext/tile_07.bin"
	.incbin	"./owari_ext/tile_08.bin"
	.incbin	"./owari_ext/tile_09.bin"
	.incbin	"./owari_ext/tile_0A.bin"
	.incbin	"./owari_ext/tile_0B.bin"
	.incbin	"./owari_ext/tile_0C.bin"

.if	.defined(OG_PAD)
	.res	(2*PPU_CHR_SIZE), 0
.endif	; OG_PAD
