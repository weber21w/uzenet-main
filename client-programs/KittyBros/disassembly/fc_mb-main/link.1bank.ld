MEMORY {
	PRG00:	start = $C000, size $3FFA, fill = yes, fillval $FF, file = "prg00.bin";
	VEC:	start = $FFFA, size $0006, fill = yes, fillval $FF, file = "prg00.bin";
	CHR01:	start = $1000, size $1000, fill = yes, fillval $FF, file = "chr01.bin";
	CHR00:	start = $0000, size $1000, fill = yes, fillval $FF, file = "chr00.bin";
}

SEGMENTS {
	CODE:		load = PRG00, type = ro;
	VECTORS:	load = VEC,   type = ro;
	CHR01DATA:	load = CHR01, type = ro;
	CHR00DATA:	load = CHR00, type = ro;
}
