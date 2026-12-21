/* Original SD-font/flash-letter/percent glyph loading and mono expansion. */
static void HudGlyphReference(u8 c,u8 slot){
    u8 *bits=s240_pair_lut+48;
    if(c<20)SpiReadSmall1((u16)HUD_FONT_SPI+(u8)(c<<3),bits,8);
    else {
        if(c==46)memcpy_P(bits,PSTR("\x62\x64\x08\x10\x20\x4c\x8c"),8);
        else {
            const u8 *source=error_font[c-20];
            for(u8 y=0;y<7;++y)bits[y]=pgm_read_byte(source+y)<<2;
            bits[7]=0;
        }
    }
    MonoTile(bits,s240_cache+104+(u8)(slot<<2),256,hud_pair);
}
