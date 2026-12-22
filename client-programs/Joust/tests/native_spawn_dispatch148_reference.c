/* Build-73 C dispatcher, retained for actual-AVR call-order comparisons.
 * The old unused coverage lookup is intentionally retained: AVR pgm reads
 * are volatile, so this is part of that implementation's measured work.
 */
#include <stdint.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;
struct SpriteStruct {u8 x,y,tileIndex,flags;};
extern struct SpriteStruct sprites[];
extern const u16 sprites_tile_banks[];
extern u8 i,joust_native_cell_count,joust_native_tile_scratch[];
extern volatile u8 joust_native_blit_count;
extern const u8 *const JoustNativeRowMaps[] PROGMEM;
extern const u8 *const JoustNativeCoverage[] PROGMEM;
extern u8 JoustAcquireSpriteSlots(u16,u8,u8 *);
extern void JoustCommitSpriteSlots(u16,u8,const u8 *);
extern void JoustNormalCell(u8,u8,u8,u8,const u8 *);
extern void JoustTintCell(const u8 *,const u8 *,u8,u8,u8,const u8 *,u8);
static const u8 tints[4] PROGMEM={0,12,3,13};
void __attribute__((noinline)) ProcessReference(void){
 joust_native_blit_count=0;
 for(i=0;i<joust_native_cell_count;i++){
  u8 flags=sprites[i].flags,sx=sprites[i].x,sy=sprites[i].y;
  u8 *slots=joust_native_tile_scratch+1;
  u8 dx=sx&7,dy=sy&7;
  u16 cell=(u16)(sy>>3)*20+(sx>>3);if(sx>=248)cell-=32;
  u8 fresh=JoustAcquireSpriteSlots(cell,flags,slots);
  u8 tile=sprites[i].tileIndex&63;
  if(!(flags&2))JoustNormalCell(flags,tile,dx,dy,slots);
  else{
   const u8 *src=(const u8 *)sprites_tile_banks[flags>>6];
   const u8 *rows=(const u8 *)pgm_read_word(JoustNativeRowMaps+(flags>>6))+(u16)tile*8;
   (void)pgm_read_word(JoustNativeCoverage+(flags>>6));
   u8 color=pgm_read_byte(tints+(sprites[i].tileIndex>>6));
   if((flags>>6)==1 && tile>=11 && tile<14)color|=128;
   JoustTintCell(src,rows,dx,dy,flags&1,slots,color);
  }
  JoustCommitSpriteSlots(cell,fresh,slots);
 }
}
