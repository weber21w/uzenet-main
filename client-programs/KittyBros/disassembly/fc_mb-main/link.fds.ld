MEMORY {
	KYODAKU:	start = $2800, size $00E0, fill = yes, fillval $FF, file = "kyodaku_.bin";
	PRG00:		start = $6400, size $48A0, fill = yes, fillval $FF, file = "mario.bin";
	PRG_SIDEA:      start = $6000, size $7FF6, fill = yes, fillval $FF, file = "pr_sidea.bin";
	VEC:		start = $FFF6, size $000A, fill = yes, fillval $FF, file = "pr_sidea.bin";
	PRG_OSHIRASE:	start = $6000, size $1000, fill = yes, fillval $FF, file = "oshirase_a.bin";
	PRG_ERR_CHR:	start = $C700, size $0100, fill = yes, fillval $FF, file = "err_chr.bin";
	PRG_SOUND_B_A:	start = $D062, size $006C, fill = yes, fillval $FF, file = "sound_ba.bin";
	PRG_SOUND_B_B:	start = $D371, size $0A45, fill = yes, fillval $FF, file = "sound_bb.bin";
	PRG_OIWAI_1:	start = $ADA0, size $0C60, fill = yes, fillval $FF, file = "oiwai_1.bin";
	PRG_SLOT:	start = $7000, size $1800, fill = yes, fillval $FF, file = "srot.bin";
	PRG_OWARI_2:	start = $7000, size $1300, fill = yes, fillval $FF, file = "owari_2.bin";
	PRG_CGE_OBJ:	start = $6000, size $0E00, fill = yes, fillval $FF, file = "cge_obj.bin";
	PRG_SCOR:       start = $C6A0, size $0060, fill = yes, fillval $FF, file = "scor.bin";
	CHR_BASE:       start = $0000, size $2000, fill = yes, fillval $FF, file = "cge_mari.bin";
	CHR_TITLE:      start = $0000, size $2000, fill = yes, fillval $FF, file = "titlchr.bin";
	CHR_OSHIRASE_A:	start = $0000, size $1000, fill = yes, fillval $FF, file = "oshirase_b.bin";
	CHR_OSHIRASE_B:	start = $1000, size $1000, fill = yes, fillval $FF, file = "oshirase_c.bin";
	CHR_CGE_SLOT:	start = $0000, size $1000, fill = yes, fillval $FF, file = "cge_srot.bin";
}

SEGMENTS {
	KYODAKUDATA:		load = KYODAKU,        type = ro;
	CODE:			load = PRG00,          type = rw;
	VECTORS:		load = VEC,            type = rw;
	PR_SIDEA_CODE:		load = PRG_SIDEA,      type = rw;
	PRG_OSHIRASE_CODE:	load = PRG_OSHIRASE,   type = rw;
	PRG_ERR_CHR_DATA:	load = PRG_ERR_CHR,    type = rw;
	PRG_SOUND_B_A_CODE:	load = PRG_SOUND_B_A,  type = rw;
	PRG_SOUND_B_B_CODE:	load = PRG_SOUND_B_B,  type = rw;
	PRG_OIWAI_1_CODE:	load = PRG_OIWAI_1,    type = rw;
	PRG_SLOT_CODE:		load = PRG_SLOT,       type = rw;
	PRG_OWARI_2_CODE:	load = PRG_OWARI_2,    type = rw;
	PRG_CGE_OBJ_DATA:	load = PRG_CGE_OBJ,    type = rw;
	PRG_SCOR_DATA:		load = PRG_SCOR,       type = rw;
	CHR00DATA:		load = CHR_BASE,       type = ro;
	CHR01DATA:		load = CHR_BASE,       type = ro;
	CHR_TITLE_DATA:         load = CHR_TITLE,      type = ro;
	CHR_OSHIRASE_A_DATA:	load = CHR_OSHIRASE_A, type = ro;
	CHR_OSHIRASE_B_DATA:	load = CHR_OSHIRASE_B, type = ro;
	CHR_CGE_SLOT_DATA:	load = CHR_CGE_SLOT,   type = ro;
}
