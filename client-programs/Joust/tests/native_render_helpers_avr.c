#include <avr/pgmspace.h>
#include <string.h>
#include "joust7800_types.h"
#define JOUST_UZEBOX_ASSET_PROGMEM PROGMEM
#include "joust_native_asset_banks.h"
#include "videoMode13/paletteTable.h"
struct {u8 before[4],tiles[49*32],after[4];} pixels __attribute__((section(".bss.fixture_pixels")));
__asm__(".global ram_tiles\n.set ram_tiles,pixels+4");
volatile u8 render_result,render_marker,render_error;
volatile u16 render_case;
static u8 expected[32];
static const u8 limits[]={sizeof(JoustUzeboxTileBankActorsWork),sizeof(JoustUzeboxTileBankRidersEggsWork),sizeof(JoustUzeboxTileBankLargeEffectsWork),sizeof(JoustUzeboxTileBankHudWork)};
extern void JoustPatchBackground(u8,const u8 *),CopyTileToRam(u8,u8);
extern u8 JoustSpriteCoverage(u8,u8,u8,u8,u8),JoustPartitionCoverage(const u8 *,u8,u8,u8);
/* Identical unrolled copy contract to Mode 13, with a relocatable ROM base. */
__asm__(".section .text.CopyTileToRam,\"ax\",@progbits\n.global CopyTileToRam\nCopyTileToRam:\n"
 "ldi r18,32\nmul r24,r18\nmovw r30,r0\nsubi r30,lo8(-(JoustUzeboxTileBankBg))\nsbci r31,hi8(-(JoustUzeboxTileBankBg))\n"
 "mul r22,r18\nmovw r26,r0\nsubi r26,lo8(-(ram_tiles))\nsbci r27,hi8(-(ram_tiles))\n"
 ".rept 32\nlpm r0,Z+\nst X+,r0\n.endr\nclr r1\nret\n");
static __attribute__((noinline)) void reference_patch(u8 slot,const u8 *p){
 u8 base=pgm_read_byte(p),color=pgm_read_byte(p+1);CopyTileToRam(base&127,slot);
 u8 *out=pixels.tiles+(u16)slot*32;
 for(u8 row=0;row<3;row++){
  u8 mask=pgm_read_byte(p+row+1);
  for(u8 pair=0;pair<4;pair++){
   u8 original=pgm_read_byte(PaletteExtendedToStandardTable+*out),lo=original&15,hi=original>>4;
   if(base&128){if(lo==JOUST_BG_GREY)lo=color;if(hi==JOUST_BG_GREY)hi=color;}
   else{if(lo==0||lo==JOUST_BG_GOLD)lo=mask&1?JOUST_BG_GOLD:0;if(hi==0||hi==JOUST_BG_GOLD)hi=mask&2?JOUST_BG_GOLD:0;}
   *out++=pgm_read_byte(PaletteStandardToExtendedTable+(lo|(hi<<4)));mask>>=2;
  }
 }
}
static __attribute__((noinline)) u8 reference_coverage(u8 bank,u8 tile,u8 x,u8 y,u8 flip){
 const u8 *rows=(const u8 *)pgm_read_word(JoustNativeRowMaps+bank)+(u16)tile*8;
 const u8 *opacity=(const u8 *)pgm_read_word(JoustNativeCoverage+bank);
 u8 bits=0,left=flip?(u8)(255u<<(x&7)):(u8)(255u>>(x&7));
 for(u8 row=0;row<8;row++){
  u8 mask=pgm_read_byte(opacity+pgm_read_byte(rows+row)),q=row+(y&7)>=8?2:0;
  if(mask&left)bits|=4u<<q;
  if(mask&(u8)~left)bits|=8u<<q;
 }
 if((x>>3)==19)bits&=(u8)~0x28;
 if(x>=248)bits&=(u8)~0x14;
 if((y>>3)==22)bits&=(u8)~0x30;
 u8 col=x>>3,mask=0,row=y>>3;
 if(col>=4&&col<=15)mask|=4;
 if(col>=3&&col<=14)mask|=8;
 if(row==21)bits&=(u8)~mask;
 if(row==20)bits&=(u8)~(mask<<2);
 return bits;
}
static u8 zero_register(void){u8 v;__asm__ volatile("mov %0,r1":"=r"(v));return v;}
int main(void){
 memset(&pixels,165,sizeof pixels);
 for(render_case=0;render_case<RENDER_CASES;render_case++){
#if RENDER_PATCH
  u8 n=render_case%(sizeof(JoustNativeBgPatches)/4),slot=(render_case/(sizeof(JoustNativeBgPatches)/4))%49;
  const u8 *p=JoustNativeBgPatches[n];
  render_marker=1;JoustPatchBackground(slot,p);render_marker=2;
  if(zero_register()){render_error=1;goto fail;}
  memcpy(expected,pixels.tiles+(u16)slot*32,32);memset(pixels.tiles+(u16)slot*32,165,32);
  render_marker=3;reference_patch(slot,p);render_marker=4;
  if(memcmp(expected,pixels.tiles+(u16)slot*32,32)){render_error=2;goto fail;}
  memset(pixels.tiles+(u16)slot*32,165,32);
  for(u16 i=0;i<sizeof pixels.tiles;i++)if(pixels.tiles[i]!=165){render_error=3;goto fail;}
#else
  u8 bank=render_case&3,tile=(render_case>>2)%limits[bank];
  u8 x=(render_case*73u+(render_case>>8))&255,y=(render_case*29u+(render_case>>7))&255,flip=(render_case>>4)&1;
  if(render_case<131u*128u){
   bank=0;tile=render_case>>7;while(tile>=limits[bank]){tile-=limits[bank];bank++;}
   x=40+(render_case&7);y=32+((render_case>>3)&7);flip=(render_case>>6)&1;
  }
  render_marker=1;u8 got=JoustSpriteCoverage(bank,tile,x,y,flip);render_marker=2;
  if(zero_register()){render_error=4;goto fail;}
  render_marker=3;u8 want=reference_coverage(bank,tile,x,y,flip);render_marker=4;
  if(got!=want){render_error=5;goto fail;}
#endif
  for(u8 i=0;i<4;i++)if(pixels.before[i]!=165||pixels.after[i]!=165){render_error=6;goto fail;}
 }
 render_result=0xa5;for(;;){}
fail:render_result=0x5a;for(;;){}
}
