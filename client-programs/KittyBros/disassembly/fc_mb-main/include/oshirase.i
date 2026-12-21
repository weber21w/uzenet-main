.ifndef	OSHIRASE_I
OSHIRASE_I	= 1

NAME_GENDER_X		= $FF
NAME_GENDER_M		= $00
NAME_GENDER_F		= $01
NAME_REG_TBL_A_ROW_SHORT_LEN	= 10

INFO_SCRIPT_CTRL	= $F0
INFO_SCRIPT_LINE_BREAK	= $FD
INFO_SCRIPT_PAGE_BREAK	= $FE
INFO_SCRIPT_END		= $FF

INFO_shellcreeper_HEIGHT	= 6
INFO_shellcreeper_WIDTH	= 5
INFO_shellcreeper_CHR_SIZE	= <(info_shellcreeper_chr_a_end-info_shellcreeper_chr_a)

	.enum	info_shellcreeper_ani_frame
		frame_a		= <((info_shellcreeper_chr_a-info_shellcreeper_chr)/(INFO_shellcreeper_CHR_SIZE))
		frame_b		= <((info_shellcreeper_chr_b-info_shellcreeper_chr)/(INFO_shellcreeper_CHR_SIZE))
		frame_c		= <((info_shellcreeper_chr_c-info_shellcreeper_chr)/(INFO_shellcreeper_CHR_SIZE))
		frame_d		= <((info_shellcreeper_chr_d-info_shellcreeper_chr)/(INFO_shellcreeper_CHR_SIZE))
		frame_e		= <((info_shellcreeper_chr_e-info_shellcreeper_chr)/(INFO_shellcreeper_CHR_SIZE))
		frame_f		= <((info_shellcreeper_chr_f-info_shellcreeper_chr)/(INFO_shellcreeper_CHR_SIZE))
		frame_g		= <((info_shellcreeper_chr_g-info_shellcreeper_chr)/(INFO_shellcreeper_CHR_SIZE))
		count
	.endenum

.endif	; OSHIRASE_I
