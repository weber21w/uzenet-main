/* The production renderer, tested on the host and as an AVR program. */
#include <stdint.h>
#include <string.h>
#include "joust7800_types.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#include <stdio.h>
#define PROGMEM
#define pgm_read_byte(p) (*(const u8 *)(p))
#endif
#define RAM_TILES_COUNT 48u
#define SCREEN_TILES_V 23u
#include "paletteTable.h"
u8 ram_tiles[RAM_TILES_COUNT*32u],vram[20u*SCREEN_TILES_V];
const u8 JoustUzeboxTileBankBgRemap[149] PROGMEM={
 [0x37]=0x37,[0x38]=0x38,[0x39]=0x39,[0x3a]=0x3a
};
u8 free_tile_index;
#include "../tools/native_mode13_text.h"
volatile u8 font_result;
static u8 check(void){
 for(u8 code=32;code<127;code++){
  if(JOUST_ASCII_COMPACT && code>='A' && code<='Z')continue;
  memset(ram_tiles,165,32);JoustExpandGlyph(code,0);
  for(u8 y=0;y<8;y++)for(u8 x=0;x<8;x++){
   u8 pair=pgm_read_byte(PaletteExtendedToStandardTable+ram_tiles[y*4u+x/2u]);
   u8 got=x&1u?pair>>4u:pair&15u;
   u8 index=code-32u-(JOUST_ASCII_COMPACT && code>'Z'?26u:0u);
   u8 want=x>=1u && x<=5u && (JOUST_READ_BYTE(JoustAsciiFont[index],x-1u)&(1u<<y))?12u:0u;
   if(got!=want)return 1;
  }
 }
 memset(vram,99,sizeof(vram));free_tile_index=0;
 if(JoustNative_DrawText(0,0,"D3th_Add3r",20)!=10)return 2;
 if(free_tile_index!=6 || vram[1]!=vram[8])return 3;
 if(vram[0]!=(u8)(128u+pgm_read_byte(JoustUzeboxTileBankBgRemap+0x3a)))return 4;
 if(vram[5]!=(u8)(128u+pgm_read_byte(JoustUzeboxTileBankBgRemap+0x37)))return 5;
 if(vram[10]!=99)return 6;
 free_tile_index=0;memset(vram,99,sizeof(vram));
 if(JoustNative_DrawText(18,22,"xyzz",255)!=2 || vram[457]!=99)return 7;
 if(vram[458]>=48 || vram[459]>=48)return 8;
 u8 saved=free_tile_index;
 if(JoustNative_DrawText(20,0,"x",1) || JoustNative_DrawText(0,23,"x",1) || JoustNative_DrawText(0,0,0,1))return 9;
 if(free_tile_index!=saved)return 10;
 char bounded[1]={'x'};
 if(JoustNative_DrawText(0,0,bounded,1)!=1)return 11;
 free_tile_index=47;memset(ram_tiles,165,sizeof(ram_tiles));
 if(JoustNative_DrawText(0,0,"aaaa",20)!=4 || free_tile_index!=48)return 12;
 if(vram[0]!=47 || vram[1]!=47 || vram[3]!=47)return 13;
 for(u16 i=0;i<47u*32u;i++)if(ram_tiles[i]!=165)return 14;
 if(JoustNative_DrawText(0,1,"x",1)!=0 || free_tile_index!=48)return 15;
 if(JoustNative_DrawText(0,1," ABC",4)!=4 || free_tile_index!=48)return 16;
 free_tile_index=0;
 const char unsupported[2]={(char)128,0};
 if(JoustNative_DrawText(0,0,unsupported,1)!=1)return 17;
 if(JoustNative_DrawText(0,1,"?",1)!=1 || memcmp(ram_tiles,ram_tiles+32,32))return 18;
 free_tile_index=0;
 if(JoustNative_DrawText(0,0,"abcdefghijklmnopqrst",255)!=20 || free_tile_index!=20)return 19;
 return 0;
}
int main(void){
#ifdef __AVR__
 extern u8 _end;
 volatile u8 *guard=&_end;
 for(u8 i=0;i<48;i++)guard[i]=105;
#endif
 u8 error=check();
#ifdef __AVR__
 for(u8 i=0;i<48;i++)if(guard[i]!=105)error=20;
 font_result=error?0x5a:0xa5;for(;;){}
#else
 if(error){fprintf(stderr,"Native text failure %u\n",error);return 1;}
 puts("Native text: 95 glyphs, names, clipping, bounds, exhaustion and reuse passed");return 0;
#endif
}
