#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <uzebox.h>
#define PoolBallBank0 ReferenceBall0
#define PoolBallBank1 ReferenceBall1
#define PoolBallBank2 ReferenceBall2
#include "../mode13_ball_banks_net.inc"
#undef PoolBallBank0
#undef PoolBallBank1
#undef PoolBallBank2
#define POOL_HOST_BITMAP 1
#include "../spi_bitmap_renderer.c"
u8 m74_config,m74_m4_bank,palette_host[16];
u16 m74_m4_addr;
uintptr_t m74_paddr=(uintptr_t)palette_host;
volatile u8 sync_flags;
static u8 memory[65536],inject_cancel;
static void (*callback)(void);
u8 SpiRamInit(void){return 1;}
void SetUserPreVsyncCallback(void(*fn)(void)){callback=fn;}
void SpiRamReadInto(u8 bank,u16 addr,void* p,u16 n){assert(!bank);memcpy(p,memory+addr,n);if(inject_cancel){memset(p,0,n);sync_flags^=2;inject_cancel=0;}}
void SpiRamWriteFrom(u8 bank,u16 addr,void* p,u16 n){assert(!bank);if(inject_cancel){sync_flags^=2;inject_cancel=0;return;}memcpy(memory+addr,p,n);}
static u8 pixel(u8 buffer,u8 x,u8 y){
 u16 base=(u16)buffer*FRAME_STRIDE;
 u16 address;
 if(x<24)address=RIGHT_BYTES+(u16)y*12+(x>>1);else address=(u16)y*84+((x-24)>>1);
 u8 pair=memory[base+address];
 return x&1?pair&15:pair>>4;
}
static u8 expected(u8 x,u8 y){
 u16 cell=(u16)(y>>3)*24+(x>>3);
 u8 pair=pgm_read_byte(PoolTableTiles+(u16)(vram[cell]-128)*32+(u16)(y&7)*4+((x&7)>>1));
 u8 result=x&1?pair>>4:pair&15;
 for(u8 i=0;i<16+overlay_count;i++){
  struct SpriteStruct s;
  if(i<16){s.x=bitmap_balls[i].x;s.y=bitmap_balls[i].y;s.tileIndex=0;s.flags=0;}
  else s=overlay_stage[i-16];
  if(x<s.x||x>=s.x+8||y<s.y||y>=s.y+8)continue;
  u8 sx=x-s.x,sy=y-s.y;
  u8 code=i<16?bitmap_balls[i].code:0;
  const u8* source=i>=16?bank_source(s.flags)+(u16)s.tileIndex*32:
   (code<32?ReferenceBall0+(u16)code*32:
    (code<56?ReferenceBall1+(u16)(code-32)*32:
     (code<89?ReferenceBall2+(u16)(code-56)*32:PoolBallBank3+(u16)(code-89)*32)));
  pair=pgm_read_byte(source+(u16)sy*4+(sx>>1));
  u8 color=sx&1?pair>>4:pair&15;if(color!=15)result=color;
 }
 return result;
}
int main(void){
 Pool_RenderInit();Pool_DrawTable();
 for(u8 i=0;i<15;i++)assert(bitmap_palette[i]==pgm_read_byte(PoolMode13Palette+i));
 for(u8 frame=0;frame<80;frame++){
  Pool_RenderBegin();Pool_DrawTable();
  Pool_BitmapPhysicsBackground(frame!=37);
  Pool_DrawHudText_P(0,0,frame&1?PSTR("PLAYER ONE"):PSTR("OPEN"));
  for(u8 i=0;i<16;i++){
   Pool_LoadBallFrame4bpp(i,i>=9?BALL_STRIPE:(i==8?BALL_EIGHT:(i?BALL_SOLID:BALL_CUE)),i,frame%32,8,frame%9?8:2+(i%3)*2);
   Pool_StampBallBlock(i,12+((i*11+frame)%156),40+((i*13+frame)%64),8);
  }
  if(frame&1)Pool_DrawAimDot(37,75,4);
  if(frame==37)vram[7*24+5]=POOL_TILE_BASE+POOL_TILE_RAIL_H;
  u8 previous=bitmap_front;u16 previous_count=gBitmapFrames;
  if(frame==3)inject_cancel=1;
  Pool_RenderEnd();assert(bitmap_front==previous&&gBitmapFrames==previous_count&&bitmap_pending);
  u8 back=previous^1;
  for(u8 y=0;y<136;y++)for(u8 x=0;x<192;x++)assert(pixel(back,x,y)==expected(x,y));
  callback();assert(bitmap_front==back&&!bitmap_pending&&m74_m4_addr==back*FRAME_STRIDE);
  for(u8 y=32;y<128;y++)for(u8 x=0;x<24;x++){
   u8 b=bitmap_rows[(y>>3)-3].data[(u16)(y&7)*12+(x>>1)];
   assert((x&1?b&15:b>>4)==pixel(back,x,y));
  }
 }
 /* Every legacy dot offset, including tile-edge clamping 
  * must retain its exact two-by-two white footprint after atlas sharing. */
 for(u8 dy=0;dy<8;dy++)for(u8 dx=0;dx<8;dx++){
  Pool_RenderBegin();Pool_DrawTable();for(u8 i=0;i<16;i++)Pool_HideBall(i);
  u8 x=40+dx,y=72+dy,ox=x-(dx==7),oy=y-(dy==7);
  Pool_DrawAimDot(x,y,8);Pool_RenderEnd();u8 back=bitmap_front^1;
  for(u8 yy=70;yy<89;yy++)for(u8 xx=38;xx<57;xx++){
   u8 want=(xx>=ox && xx<ox+2 && yy>=oy && yy<oy+2)?8:2;
   assert(pixel(back,xx,yy)==want);
  }
  callback();
 }
 /* Catch up the other bank, then prove stable scenes stop generating swaps. */
 for(u8 i=0;i<3;i++){Pool_RenderEnd();if(bitmap_pending)callback();}
 u16 stable_count=gBitmapFrames;
 for(u8 i=0;i<20;i++){Pool_RenderEnd();assert(!bitmap_pending&&gBitmapFrames==stable_count);}
 assert(gBitmapSpiRetries>0);
 puts("SPI bitmap: both buffers match independent pixel oracle, all 16 pixel-positioned balls, dirty background restoration, atomic swaps, interrupted SPI retry: PASS");
}
