#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;
#define PROGMEM
#define pgm_read_byte(p) (*(const u8 *)(p))
#define pgm_read_word(p) (*(p))
#define JOUST_SPAWN_FEET_FIRST 11 /* Synthetic fixture; only bank zero is drawn. */
#define SPRITE_FLIP_X 1
#define SPRITE_FLIP_Y 2
#define TRANSPARENT_COLOR 15
#include "paletteTable.h"
static u8 ram_tiles[1024], original[32], expected[32], source[64];
static uintptr_t sprites_tile_banks[4];
static struct{u8 tileIndex,flags,x,y;}sprites[1];
#include "../tools/native_mode13_blit.c"
#include "../tools/native_mode13_coverage.h"
#define VRAM_TILES_H 2
#define RAM_TILES_COUNT 4
static u8 vram[4],free_tile_index;
u8 joust_native_cell_count=1;
u8 joust_native_tile_scratch[5];
volatile u8 joust_native_blit_count;
static u8 source_masks[8];
static const u8 source_rows[8]={0,1,2,3,4,5,6,7};
const u8 *const JoustNativeRowMaps[4]={source_rows,source_rows,source_rows,source_rows};
const u8 *const JoustNativeCoverage[4]={source_masks,source_masks,source_masks,source_masks};
static u8 source_vertical[1];
const u8 *const JoustNativeVerticalBounds[4]={source_vertical,source_vertical,source_vertical,source_vertical};
static void CopyTileToRam(u8 tile,u8 slot){(void)tile;memcpy(ram_tiles+slot*32,original,32);}
/* Host-only models of the newly standalone AVR destination helpers. */
u8 JoustAcquireSpriteSlots(u16 cell,u8 flags,u8 *slots){
 u8 fresh=0;
 for(u8 q=0;q<4;q++){
  slots[q]=255;if(!(flags&(4u<<q)))continue;
  u16 pos=cell+(q&1)+((q&2)?VRAM_TILES_H:0);u8 tile=vram[pos];
  if(tile>=128){if(free_tile_index>=RAM_TILES_COUNT)continue;tile=free_tile_index++;CopyTileToRam(vram[pos]-128,tile);fresh|=1u<<q;}
  slots[q]=tile;joust_native_blit_count++;
 }
 return fresh;
}
void JoustCommitSpriteSlots(u16 cell,u8 fresh,const u8 *slots){
 for(u8 q=0;q<4;q++)if(fresh&(1u<<q))vram[(u16)(cell+(q&1)+((q&2)?VRAM_TILES_H:0))]=slots[q];
}
#define i joust_native_tile_scratch[0]
#include "../tools/native_mode13_compositor.c"
#undef i
static u8 nibble(u8 pair,unsigned x){return x&1?pair>>4:pair&15;}
int main(void){
 unsigned cases=0;
 for(unsigned seed=0;seed<16;seed++){
  for(unsigned i=0;i<32;i++){source[i]=(i*37+seed*13)&255;original[i]=PaletteStandardToExtendedTable[((i+seed)%15)|(((i*7+seed)%15)<<4)];}
  sprites_tile_banks[0]=(uintptr_t)source;
  for(unsigned flip=0;flip<4;flip++)for(unsigned dy=0;dy<8;dy++)for(unsigned dx=0;dx<8;dx++)for(unsigned ty=0;ty<2;ty++)for(unsigned tx=0;tx<2;tx++){
   memcpy(ram_tiles,original,32);memcpy(expected,original,32);sprites[0].flags=flip;
   for(unsigned y=0;y<8;y++)for(unsigned x=0;x<8;x++){
    int destx=(int)x+dx-tx*8,desty=(int)y+dy-ty*8;
    if(destx<0||destx>7||desty<0||desty>7)continue;
    unsigned sx=flip&1?7-x:x,sy=flip&2?7-y:y;
    u8 color=nibble(source[sy*4+sx/2],sx);if(color==15)continue;
    unsigned idx=desty*4+destx/2;u8 pair=PaletteExtendedToStandardTable[expected[idx]];
    pair=destx&1?(pair&15)|(color<<4):(pair&240)|color;
    expected[idx]=PaletteStandardToExtendedTable[pair];
   }
   BlitSpriteExtended(0,0,(ty<<8)|tx,(dy<<8)|dx);
   if(memcmp(expected,ram_tiles,32)){fprintf(stderr,"blit mismatch seed=%u flip=%u offset=%u,%u quadrant=%u,%u\n",seed,flip,dx,dy,tx,ty);return 1;}
   cases++;
  }
 }
 printf("Native blitter: %u clipping/flip/transparency cases passed\n",cases);
 cases=0;
 for(unsigned seed=0;seed<20;seed++){
  for(unsigned n=0;n<32;n++){source[n]=(n*37+seed*13)&255;original[n]=PaletteStandardToExtendedTable[((n+seed)%15)|(((n*7+seed)%15)<<4)];}
  if(seed>=16){memset(source,255,32);if(seed==17)source[12]=0xF2;if(seed==18)source[31]=0x3F;if(seed==19)for(unsigned row=0;row<8;row++)source[row*4]=0xF4;}
  memset(source_masks,0,8);
  for(unsigned yy=0;yy<8;yy++)for(unsigned xx=0;xx<8;xx++)if(nibble(source[yy*4+xx/2],xx)!=15)source_masks[yy]|=1u<<xx;
  unsigned first=8,last=0;
  for(unsigned yy=0;yy<8;yy++)if(source_masks[yy]){if(first==8)first=yy;last=yy;}
  source_vertical[0]=first==8?128:first|(last<<3);
  sprites_tile_banks[0]=(uintptr_t)source;
  for(unsigned mode=0;mode<8;mode++)for(unsigned dy=0;dy<8;dy++)for(unsigned position=0;position<16;position++){
   unsigned flip=(mode&1)|(mode>=2?2:0),dx=position&7,left=position<8?dx:248+dx;
   memset(vram,128,4);sprites[0].x=left;sprites[0].y=dy;sprites[0].tileIndex=(mode>>1)<<6;
   u8 masks[8]={0};
   for(unsigned yy=0;yy<8;yy++)for(unsigned xx=0;xx<8;xx++){
    unsigned sy=yy;
    if(nibble(source[sy*4+xx/2],xx)!=15)masks[yy]|=1u<<xx;
   }
   u8 coverage=JoustCoverageMask(masks,dx,dy,flip&1);
   if(left>=248)coverage&=~0x14;
   sprites[0].flags=flip|coverage;
   free_tile_index=seed&1u;
   if(free_tile_index){vram[0]=0;memcpy(ram_tiles,original,32);}
   ProcessSprites();
   for(unsigned y=0;y<16;y++)for(unsigned x=0;x<16;x++){
    unsigned index=(y&7)*4+(x&7)/2,q=(y/8)*2+x/8;
    u8 want=nibble(PaletteExtendedToStandardTable[original[index]],x);
    unsigned local=(u8)(x-left);
    if(local<8 && y>=dy && y<dy+8){
     unsigned sx=flip&1?7-local:local,sy=y-dy;
     static const u8 tints[4]={0,12,3,13};
     u8 color=nibble(source[sy*4+sx/2],sx);if(color!=15)want=(flip&2)?tints[mode>>1]:color;
    }
    u8 pair=vram[q]<128?ram_tiles[vram[q]*32+index]:original[index];
    if(nibble(PaletteExtendedToStandardTable[pair],x)!=want){fprintf(stderr,"cell mismatch seed=%u flip=%u offset=%u,%u pixel=%u,%u actual=%u expected=%u flags=%u tiles=%u,%u,%u,%u\n",seed,flip,dx,dy,x,y,nibble(PaletteExtendedToStandardTable[pair],x),want,sprites[0].flags,vram[0],vram[1],vram[2],vram[3]);return 1;}
   }
   cases++;
  }
 }
 printf("Native cell compositor: %u full-cell cases passed\n",cases);return 0;
}
