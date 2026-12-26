/* Compact RAM-tile glyph helpers for Sokoban World. */

static __attribute__((noinline)) void copy_glyph_ram(u8 x, u8 y, u8 tile, u8 ramoff,
                                                     u8 sc, u8 dc, u8 sc2, u8 dc2) {
	u16 toff = (u16)tile << 6;
	u16 roff = (u16)ramoff << 6;
	for(u8 j=0; j<64; j++){
		u8 t = pgm_read_byte(&GameTiles[toff++]);
		if(t == sc) t = dc;
		else if(t == sc2) t = dc2;
		ram_tiles[roff++] = t;
	}
	vram[(u16)y*30u + x] = ramoff;
}

static __attribute__((noinline)) void print_ram_str(u8 x, u8 y, const char *string, u8 ramoff,
                                                    u8 sc, u8 dc, u8 sc2, u8 dc2, s8 coff) {
	u8 c;
	while((c = pgm_read_byte(string++)) != 0){
		if(coff >= 0 && c == '3'){ x++; continue; }
		u8 d2 = (coff >= 0) ? pgm_read_byte(&colormap[(u8)coff]) : dc2;
		if(coff >= 0 && ++coff > 3) coff = 0;
		copy_glyph_ram(x++, y, (u8)(((c & 127u) - 32u) + FONTSTART - 19u), ramoff++, sc, dc, sc2, d2);
		if(x > 29) break;
	}
}
#define printramtilesfancy(x,y,s,r,sc,dc,sc2,dc2) print_ram_str((x),(y),(s),(r),(sc),(dc),(sc2),(dc2),-1)
#define printrainbow(x,y,s,r,sc,dc,co)            print_ram_str((x),(y),(s),(r),(sc),(dc),0xFFu,0u,(s8)(co))
