/* Host-only oracle: original indexed art, independent of packed metadata. */
#include "sprite_oracle.h"
static unsigned coverage_cases, coverage_before, coverage_after;
static void reference_piece(uint8_t *expected,uint8_t *seen,uint8_t *nominal,
                            unsigned tile,unsigned flags,int x,int y){
 for(int yy=0;yy<8;yy++)for(int xx=0;xx<8;xx++){
  int dx=x+xx,dy=y+yy;if(dx<0 || dx>=160 || dy<0 || dy>=144)continue;
  unsigned cell=dy/8*20+dx/8;nominal[cell]=1;
  uint8_t color=reference_sprites[tile][(flags&2?7-yy:yy)*8+(flags&1?7-xx:xx)];
  if(!color)continue;
  seen[cell]=1;unsigned at=dy*80+dx/2,shift=(dx&1)?0:4;
  expected[at]=(expected[at]&~(15<<shift))|(color<<shift);
 }
}
static void coverage_case(unsigned tile,unsigned flags,int x,int y,unsigned overlap){
 uint8_t expected[11520],seen[360]={0},nominal[360]={0};
 memset(expected,0x22,sizeof(expected));memset(spi_memory+bank*65536+CLEAN_PIXELS,0x22,11520);
 memset(vram,255,360);memset(attributes,128,360);live_count=live_error=0;
 reference_piece(expected,seen,nominal,tile,flags,x,y);
 struct MoleSprite piece={(uint8_t)x,(uint8_t)y,tile,flags};DrawSprite(&piece);
 if(overlap){
  piece=(struct MoleSprite){(uint8_t)(x+1),(uint8_t)(y+1),(tile+1)%MOLE_SPI_SPRITE_COUNT,flags^3};
  reference_piece(expected,seen,nominal,piece.tileIndex,piece.flags,x+1,y+1);DrawSprite(&piece);
 }
 unsigned occupied=0,rectangles=0;
 for(unsigned cell=0;cell<360;cell++){
  occupied+=seen[cell];rectangles+=nominal[cell];
  assert((vram[cell]!=255)==!!seen[cell]);
  if(!seen[cell])continue;
  for(unsigned row=0;row<8;row++)for(unsigned col=0;col<4;col++)
   assert(pixels[vram[cell]&127][row*4+col]==expected[(cell/20*8+row)*80+cell%20*4+col]);
 }
 assert(!live_error && live_count==occupied);
 coverage_cases++;coverage_before+=rectangles;coverage_after+=occupied;
}
static void verify_sprite_coverage(void){
 for(unsigned tile=0;tile<MOLE_SPI_SPRITE_COUNT;tile++)for(unsigned flags=0;flags<4;flags++){
  for(unsigned y=0;y<8;y++)for(unsigned x=0;x<8;x++){
   coverage_case(tile,flags,40+x,40+y,0);
   coverage_case(tile,flags,40+x,40+y,1);
  }
  const int xs[]={-7,-1,0,153,159},ys[]={-7,-1,0,137,143};
  for(unsigned y=0;y<5;y++)for(unsigned x=0;x<5;x++)coverage_case(tile,flags,xs[x],ys[y],0);
 }
 /* An empty piece and an irregular piece whose full bounds cross four cells. */
 uint8_t record[MOLE_SPI_SPRITE_BYTES]={0};
 SpiRamWriteFrom(0,SPRITE_ATLAS,record,sizeof(record));
 memset(vram,255,360);live_count=0;
 struct MoleSprite piece={41,41,0,0};DrawSprite(&piece);assert(!live_count);
 record[0]=0x40;record[31]=4;record[32]=record[33]=0x80;record[34]=1;record[41]=128;
 SpiRamWriteFrom(0,SPRITE_ATLAS,record,sizeof(record));DrawSprite(&piece);assert(live_count==2);
 /* Centered 14x14 ball in four nominal 8x8 pieces: the critical alignment
  * touches 4 real destination cells instead of the old rectangle union's 9. */
 memset(vram,255,360);live_count=0;
 for(unsigned tile=0;tile<4;tile++){
  memset(record,0,sizeof(record));unsigned px=tile%2,py=tile/2;
  for(unsigned y=0;y<8;y++)for(unsigned x=0;x<8;x++){
   if(px*8+x<1 || px*8+x>14 || py*8+y<1 || py*8+y>14)continue;
   record[y*4+x/2]|=4<<((x&1)?0:4);record[34+y]|=1<<x;
  }
  record[32]=(px?0:1)|((px?7:8)<<4);record[33]=(py?0:1)|((py?7:8)<<4);
  SpiRamWriteFrom(0,SPRITE_ATLAS+tile*MOLE_SPI_SPRITE_BYTES,record,sizeof(record));
  piece=(struct MoleSprite){47+px*8,47+py*8,tile,0};DrawSprite(&piece);
 }
 assert(live_count==4);
 FILE *report=fopen("sprite-coverage.json","w");assert(report);
 fprintf(report,"{\"passed\":true,\"cases\":%u,\"rectangle_cells\":%u,\"opaque_cells\":%u,\"ball_before\":9,\"ball_after\":4}\n",coverage_cases,coverage_before,coverage_after);fclose(report);
 printf("PASS sprite coverage: %u cases, %u -> %u cells; 14x14 ball 9 -> 4\n",coverage_cases,coverage_before,coverage_after);
}
