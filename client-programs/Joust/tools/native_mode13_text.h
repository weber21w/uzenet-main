/* Included by the native presenter and its host/AVR rendering fixtures. */
#include "joust_text.h"
#include "joust_ascii_font.h"
extern u8 free_tile_index;
extern const u8 PaletteStandardToExtendedTable[] PROGMEM;

static void JoustExpandGlyph(u8 code,u8 tile){
 u8 columns[5];
 u8 index=code-32u;
 if(JOUST_ASCII_COMPACT && code>'Z')index-=26u;
 for(u8 x=0;x<5;x++)columns[x]=JOUST_READ_BYTE(JoustAsciiFont[index],x);
 u8 *out=ram_tiles+(u16)tile*32u;
 for(u8 y=0;y<8;y++){
  *out++=pgm_read_byte(PaletteStandardToExtendedTable+((columns[0]&1u)?192u:0u));
  *out++=pgm_read_byte(PaletteStandardToExtendedTable+((columns[1]&1u)?12u:0u)+((columns[2]&1u)?192u:0u));
  *out++=pgm_read_byte(PaletteStandardToExtendedTable+((columns[3]&1u)?12u:0u)+((columns[4]&1u)?192u:0u));
  *out++=0;
  for(u8 col=0;col<5;col++)columns[col]>>=1u;
 }
}

#ifdef __AVR__
__attribute__((used,externally_visible,section(".joust_name_text")))
#endif
u8 JoustNative_DrawText(u8 x,u8 y,const char *name,u8 max_chars){
 if(!name || x>=20u || y>=SCREEN_TILES_V)return 0;
 u8 codes[20],tiles[20],cached=0,drawn=0;
 while(drawn<max_chars && x<20u){
  u8 code=(u8)*name++;if(!code)break;
  if(code<32u || code>126u)code='?';
  u8 tile;
  if(code==' ')tile=128u+pgm_read_byte(JoustUzeboxTileBankBgRemap);
  else if(code>='A' && code<='Z')tile=128u+pgm_read_byte(JoustUzeboxTileBankBgRemap+0x37u+code-'A');
  else {
   u8 i=0;while(i<cached && codes[i]!=code)i++;
   if(i<cached)tile=tiles[i];
   else {
    if(free_tile_index>=RAM_TILES_COUNT)break;
    tile=free_tile_index++;JoustExpandGlyph(code,tile);
    codes[cached]=code;tiles[cached++]=tile;
   }
  }
  vram[(u16)y*20u+x++]=tile;drawn++;
 }
 return drawn;
}
