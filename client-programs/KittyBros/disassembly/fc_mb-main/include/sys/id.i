.ifndef	ID_I
ID_I	= 1

	.enum	id_prg_size
		size_64k	= (0<<4)
		size_16k	= (1<<4)
		size_32k	= (2<<4)
		size_128k	= (3<<4)
		size_256k	= (4<<4)
		size_512k	= (5<<4)
	.endenum

	.enum	id_chr_size
		size_8k
		size_16k
		size_32k
		size_64_128k
		size_256k
	.endenum

ID_CHR_ROM	= %00000000
ID_CHR_RAM	= %00001000

ID_NAMETABLE_V	= 1
ID_NAMETABLE_H	= 0

	.enum	id_mappers
		nrom
		cnrom
		unrom
		gnrom
		mmc
	.endenum

	.enum	id_title_encoding
		none
		ascii
		jis
	.endenum

ID_LICENSEE_CODE_NINTENDO	= 1

.endif	; ID_I