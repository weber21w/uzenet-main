#include "billiards_config.h"
#if POOL_SPI_BITMAP
/* 16-colour SPI-RAM framebuffer renderer. All draw work targets the hidden
 * buffer; the video callback publishes it only after a complete render. */
#include <uzebox.h>
#include <avr/pgmspace.h>
#ifdef POOL_HOST_BITMAP
#include "tools/host_stub/bitmap.h"
#else
#include <spiram.h>
#include <avr/io.h>
#endif
#include <string.h>
#include "uze_billiards.h"
#include "pool_render_hooks.h"
#include "pool_clock.h"
#include "pool_input.h"
#include "pool_table.h"
#include "pool_math_tables.h"
#include "mode13_ball_assets.h"
#include "mode13_palette.h"

#ifndef POOL_HOST_BITMAP
#define SPRITE_BANK0 0
#define SPRITE_BANK1 64
#define SPRITE_BANK2 128
#define SPRITE_BANK3 192
#endif
#define BALL_TILE_ALIGNED_FLAG 0x10
#define OVERLAY_CRITICAL_FLAG 0x20
#ifndef OFF_SCREEN
#define OFF_SCREEN 192
#endif
#define OVERLAY_STAGE_COUNT 8
#define FRAME_BYTES 13056U
#define RIGHT_BYTES 11424U
#define FRAME_STRIDE 16384U
#define MAP_OFFSET 13200U
#define COVER_OFFSET 13616U
#define OBJECT_BYTES (16*3+OVERLAY_STAGE_COUNT*4+2)
#define FIELD_MASK 2

#ifndef POOL_HOST_BITMAP
struct SpriteStruct {u8 x,y,tileIndex,flags;};
#endif
u8 vram[24*17];
static m74_mode4_vram_t bitmap_rows[13];
#ifndef POOL_HOST_BITMAP
static const u16 bitmap_row_ptrs[32] PROGMEM={
#ifdef POOL_HOST_BITMAP
#define ROW(n) 0
#else
#define ROW(n) (u16)&bitmap_rows[(n)<4 || (n)>=16?0:(n)-3]
#endif
 ROW(0),ROW(1),ROW(2),ROW(3),ROW(4),ROW(5),ROW(6),ROW(7),ROW(8),ROW(9),
 ROW(10),ROW(11),ROW(12),ROW(13),ROW(14),ROW(15),ROW(16),ROW(16),ROW(16),
 ROW(16),ROW(16),ROW(16),ROW(16),ROW(16),ROW(16),ROW(16),ROW(16),ROW(16),
 ROW(16),ROW(16),ROW(16),ROW(16)
#undef ROW
};
static u8 row_selector[2]={0,255};
#endif
static const u8 bitmap_palette[16] PROGMEM={POOL_SPI_PALETTE_VALUES,0xad};
struct BitmapBall {u8 x,y,code;};
static struct BitmapBall bitmap_balls[16];
static struct SpriteStruct overlay_stage[OVERLAY_STAGE_COUNT];
static u8 overlay_count,dirty[34],bitmap_pixels[96];
static volatile u8 bitmap_front,bitmap_pending,bitmap_ready,bitmap_left_dirty;
static u8 bitmap_previous_left_dirty;
/* Renderer-private camera state: zero influence on lockstep or shot direction. */
static u8 camera_pose,camera_goal,camera_clock,camera_previous,camera_drag;
static u8 bitmap_physics,bitmap_physics_cached[2];
static volatile u16 gBitmapFrames,gBitmapSpiRetries,gBitmapRenderFields;
extern volatile u8 sync_flags;

/* Scanout can interrupt a short SPI transaction. Its end-of-field flag is
 * independent of the VSync counter. Repeat that transaction with a fresh
 * command/address if scanout cancelled it; never mask video/UART interrupts. */
static void spi_read_bank(u8 bank,u16 address,void* dst,u16 count){
 u8 field;do{field=sync_flags&FIELD_MASK;SpiRamReadInto(bank,address,dst,count);
 if(field!=(sync_flags&FIELD_MASK))gBitmapSpiRetries++;
 }while(field!=(sync_flags&FIELD_MASK));
}
static void spi_write_bank(u8 bank,u16 address,void* src,u16 count){
 u8 field;do{field=sync_flags&FIELD_MASK;SpiRamWriteFrom(bank,address,src,count);
 if(field!=(sync_flags&FIELD_MASK))gBitmapSpiRetries++;
 }while(field!=(sync_flags&FIELD_MASK));
}
static void spi_read(u16 address,void* dst,u16 count){spi_read_bank(0,address,dst,count);}
static void spi_write(u16 address,void* src,u16 count){spi_write_bank(0,address,src,count);}
/* Nine 9216-byte table poses: three above the practice area in bank zero,
 * six in bank one. No pose crosses a 64 KiB address boundary. */
static u16 camera_base(void){return camera_pose<3?0x9000U+(u16)camera_pose*0x2400U:(u16)(camera_pose-3)*0x2400U;}
static s8 camera_offset(s16 y){return ((s16)camera_pose-4)*(y-73)/16;}
static void bitmap_commit(void){
 if(!bitmap_pending)return;
 u8 next=bitmap_front^1;
 u16 base=(u16)next*FRAME_STRIDE;
 if(bitmap_left_dirty || bitmap_previous_left_dirty)
  for(u8 row=4;row<16;row++)SpiRamReadInto(0,base+RIGHT_BYTES+(u16)row*96,bitmap_rows[row-3].data,96);
 bitmap_previous_left_dirty=bitmap_left_dirty;
 m74_m4_bank=0;m74_m4_addr=base;
 bitmap_front=next;bitmap_pending=0;gBitmapFrames++;
 m74_config=M74_CFG_ENABLE|M74_CFG_PAL_SRC_ROM;
}
/* Twelve two-tile groups fit in the existing two bytes per tile row.
 * Keep separated moving balls from forcing a redraw of the empty space
 * between them; this matters once a hard break spreads across the table. */
static void clear_dirty(void){memset(dirty,0,sizeof dirty);}
static void mark_range(u8 first,u8 last,u8 row){
 u8 start=first>>1,end=last>>1;
 u16 bits=((2U<<end)-1U)^((1U<<start)-1U);
 u8* mask=dirty+(u16)row*2;
 mask[0]|=(u8)bits;mask[1]|=(u8)(bits>>8);
}
static void mark_object(u8 x,u8 y){
 if(x>=192 || y>=136)return;
 u8 right=(x+7)>>3,bottom=(y+7)>>3;
 if(right>23)right=23;
 if(bottom>16)bottom=16;
 for(u8 row=y>>3;row<=bottom;row++)mark_range(x>>3,right,row);
}
#include "flat3d_table.inc"
static u8 shadow_world_y;
/* The camera is strictly visual: world units, input and all Ball fields remain
 * byte-identical to Uze8Ball. Integer projection introduces no gameplay state. */
static void project(s16 x,s16 y,s16* sx,s16* sy){
 s16 d=400-y;if(d<128)d=128;
 *sx=96+((s32)(x-88)*264)/d;*sy=38+((s32)y*296)/d;
 *sx+=camera_offset(*sy);
}
static inline __attribute__((always_inline)) void put_pixel(u8 first,u8 last,s16 x,u8 color){
 if(x<first || x>=last)return;
 u8* dst=bitmap_pixels+((x-first)>>1);
 if(x&1)*dst=(*dst&240)|color;else *dst=(*dst&15)|(color<<4);
}
static void flat_background(u8 y,u8 first,u8 last){
 memset(bitmap_pixels,0x11,(last-first)>>1);
 if(y<32 || y>=128)return;
 u16 offset=pgm_read_word(flat_row_offsets+y-32);

 s8 shift=camera_offset(y);
 s16 start=shift;
 while(start<last){
  u8 limit=pgm_read_byte(flat_spans+offset++);
  s16 stop=(s16)limit+shift;
  u8 color=pgm_read_byte(flat_spans+offset++);
  s16 x=start<first?first:start,finish=stop>last?last:stop;
  if(x<finish){
   if(x&1)put_pixel(first,last,x++,color);
   u8 pair=(color<<4)|color;
   while(x+1<finish){bitmap_pixels[(x-first)>>1]=pair;x+=2;}
   if(x<finish)put_pixel(first,last,x,color);
  }
  start=stop;if(limit==192 || stop>=last)break;
 }
}
static inline __attribute__((always_inline)) u8 flat_color(u8 number){
 if(!number)return 8;
 if(number==8)return 0;
 u8 hue=(number-1)&7;return hue==6?11:9+hue;
}
/* Half-width cut-ins for circular silhouettes, including even diameters. */
static const u8 sphere_cuts[6][8] PROGMEM={
 {0,0,0,0,0,0,0,0},{1,0,1,0,0,0,0,0},
 {1,0,0,1,0,0,0,0},{1,0,0,0,1,0,0,0},
 {2,1,0,0,1,2,0,0},{2,1,0,0,0,1,2,0}
};
static void flat_ball_row(u8 first,u8 last,u8 y,const struct BitmapBall* b){
 u8 row=y-b->y,d=b->code>>4,n=b->code&15;
 if(b->x>=192 || row>=8 || !d)return;
 if(row==d && d<8){
  for(u8 x=1;x<d;x++)put_pixel(first,last,b->x+x+1,0);
  return;
 }
 if(row>=d)return;
 u8 cut=pgm_read_byte(&sphere_cuts[d-2][row]);
 u8 color=flat_color(n);
 if(n>8 && (row<d/3 || row>=d-d/3))color=8;
 u8 begin=cut,end=d-cut;
 if(b->x+begin<first)begin=first-b->x;
 if(b->x+end>last)end=last-b->x;
 for(u8 x=begin;x<end;x++){
  u8 c=color;
  /* A triangular lower-right facet preserves the complete sphere outline. */
  if(x+row>=d+1)c=(c==8?15:1);
  u8 xx=b->x+x-first;
  u8* dst=bitmap_pixels+(xx>>1);
  if(xx&1)*dst=(*dst&240)|c;else *dst=(*dst&15)|(c<<4);
 }
 if(row==1)put_pixel(first,last,b->x+cut+1,8);
 if(n==8 && row==d/2)put_pixel(first,last,b->x+d/2,8);
}
static const u8* bank_source(u8 flags){(void)flags;return PoolBallBank3;}
static void blit_row(u8 first,u8 last,u8 y,u8 x,u8 top,const u8* source,u8 tint){
 (void)tint;
 if(x>=192 || y<top || y>=top+8 || x>=last || x+8<=first)return;
 source+=(u16)(y-top)*4;
 u8 begin=x<first?first:x,end=x+8>last?last:x+8;
 u8* dst=bitmap_pixels+((begin-first)>>1);
 u8 xx=begin;
 if(xx&1){
  u8 sx=xx-x,pair=pgm_read_byte(source+(sx>>1));
  u8 color=sx&1?pair>>4:pair&15;
  if(color!=15)*dst=(*dst&240)|color;
  dst++;xx++;
 }
 while(xx+1<end){
  u8 sx=xx-x,pair;
  const u8* src=source+(sx>>1);
  u8 left=pgm_read_byte(src);
  if(sx&1)pair=(left&240)|(pgm_read_byte(src+1)&15);
  else pair=(left<<4)|(left>>4);
  if(pair!=255){
   if((pair&15)==15)*dst=(*dst&15)|(pair&240);
   else if((pair&240)==240)*dst=(*dst&240)|(pair&15);
   else *dst=pair;
  }
  dst++;xx+=2;
 }
 if(xx<end){
  u8 sx=xx-x,pair=pgm_read_byte(source+(sx>>1));
  u8 color=sx&1?pair>>4:pair&15;
  if(color!=15)*dst=(*dst&15)|(color<<4);
 }

}
static void sort_balls(u8* order){
 for(u8 i=0;i<16;i++){
  u8 pos=i;
  while(pos && bitmap_balls[order[pos-1]].y>bitmap_balls[i].y){order[pos]=order[pos-1];pos--;}
  order[pos]=i;
 }
}
static void render_span(u16 base,u8 ty,u8 first_tile,u8 last_tile,const u8* order){
 u8 first=first_tile*8,last=(last_tile+1)*8;
 u8 visible[16],count=0,top=ty*8;
 for(u8 n=0;n<16;n++){
  u8 i=order[n];const struct BitmapBall* b=&bitmap_balls[i];
  if(b->x<last && b->x+8>first && b->y<top+8 && b->y+8>top)visible[count++]=i;
 }
 for(u8 row=0;row<8;row++){
  u8 y=ty*8+row;
  if(ty>=4 && ty<16)spi_read_bank(camera_pose>=3,camera_base()+(u16)(y-32)*96+(first>>1),bitmap_pixels,(last-first)>>1);
  else memset(bitmap_pixels,0x11,(last-first)>>1);
  u8 title_font=(camera_goal&64) && (ty==1 || ty==2);
  if(!bitmap_physics || ty<4 || ty>=16)for(u8 tx=first_tile;tx<=last_tile;tx++){
   u8 index=title_font?(tx>=5 && tx<23?vram[24+3+((tx-5)>>1)]-POOL_TILE_BASE:POOL_TILE_HUD):vram[(u16)ty*24+tx]-POOL_TILE_BASE;
   /* Menus, name cards and HUD remain screen aligned and legible. */
   if(title_font || ty<4 || ty==16 || index==POOL_TILE_HUD || index>=POOL_FONT_TILE_BASE){
    u8* dst=bitmap_pixels+(tx-first_tile)*4;
    if(index>=POOL_FONT_TILE_BASE){
     u8 bits=pgm_read_byte(PoolTableTiles+864U+(u16)(index-POOL_FONT_TILE_BASE)*8+(title_font?(y-8)>>1:row));
     if(title_font){
      static const u8 doubled[16] PROGMEM={0,3,12,15,48,51,60,63,192,195,204,207,240,243,252,255};
      bits=pgm_read_byte(doubled+((tx&1)?bits>>4:bits&15));
     }
     for(u8 n=0;n<4;n++){
      *dst++=(bits&128?0x80:0x10)|(bits&64?8:1);bits<<=2;
     }
    }else{
     u8 art_index=index>=POOL_TILE_POWER_0 && index<=POOL_TILE_POWER_6?index-POOL_TILE_POWER_0+1:0;
     const u8* src=PoolTableTiles+((u16)art_index<<5)+((u16)row<<2);
     for(u8 n=0;n<4;n++){u8 pair=pgm_read_byte(src++);*dst++=(pair<<4)|(pair>>4);}
    }
   }
  }
  if((camera_goal&64) && ty==16){
   u8 w=(row==1 || row==6)?1:(row==2 || row==5)?3:0;
   for(u8 i=0;i<w;i++)put_pixel(first,last,30-w/2+i,8);
  }
  for(u8 i=0;i<count;i++){
   const struct BitmapBall* ball=&bitmap_balls[visible[i]];
   if((u8)(y-ball->y)<8)flat_ball_row(first,last,y,ball);
  }
  for(u8 i=0;i<overlay_count;i++){
   struct SpriteStruct* obj=&overlay_stage[i];
   if((u8)(y-obj->y)<8)blit_row(first,last,y,obj->x,obj->y,bank_source(obj->flags)+(u16)(obj->tileIndex-48)*32,0);
  }
  u8 start=first>>1,count=(last-first)>>1;
  if(start<12){
   u8 left=count>12-start?12-start:count;
   spi_write(base+RIGHT_BYTES+(u16)y*12+start,bitmap_pixels,left);
   if(left<count)spi_write(base+(u16)y*84,bitmap_pixels+left,count-left);
  }else spi_write(base+(u16)y*84+start-12,bitmap_pixels,count);
 }
}
/* Put the SD card into SPI idle mode, then leave it deselected. No filesystem
 * or bootloader API is needed: all runtime art is embedded in the cartridge. */
#ifndef POOL_HOST_BITMAP
static u8 sd_clock(u8 value){SPDR=value;while(!(SPSR&(1<<SPIF))){}return SPDR;}
static void release_sd_bus(void){
 PORTA|=1<<PA4;DDRA|=1<<PA4;
 PORTD|=1<<PD6;DDRD|=1<<PD6;
 PORTB|=1<<PB4;DDRB|=(1<<PB4)|(1<<PB5)|(1<<PB7);
 SPCR=(1<<SPE)|(1<<MSTR)|(1<<SPR1)|(1<<SPR0);SPSR=0;
 for(u8 i=0;i<10;i++)sd_clock(255);
 PORTD&=~(1<<PD6);sd_clock(0x40);
 for(u8 i=0;i<4;i++)sd_clock(0);
 sd_clock(0x95);
 for(u8 i=0;i<16;i++)if(!(sd_clock(255)&128))break;
 PORTD|=1<<PD6;sd_clock(255);
}
#else
static void release_sd_bus(void){}
#endif
void Pool_RenderInit(void){
 m74_config=0;
 release_sd_bus();
 bitmap_ready=SpiRamInit();
 for(camera_pose=0;camera_pose<9;camera_pose++)for(u8 y=32;y<128;y++){
  flat_background(y,0,192);
  spi_write_bank(camera_pose>=3,camera_base()+(u16)(y-32)*96,bitmap_pixels,96);
 }
 camera_pose=camera_previous=4;camera_goal=132;camera_clock=(u8)Pool_VideoClock();
 memset(bitmap_rows,0,sizeof bitmap_rows);
 for(u8 row=0;row<13;row++)bitmap_rows[row].config=4;
 memset(bitmap_rows[0].data,0x11,96);
 for(u8 i=0;i<16;i++)bitmap_balls[i].x=OFF_SCREEN;
 #ifndef POOL_HOST_BITMAP
 m74_rows=(u16)row_selector;m74_vaddr=(u16)bitmap_row_ptrs;
#endif
 #ifndef POOL_HOST_BITMAP
 m74_paddr=(u16)bitmap_palette;
#endif
 /* Both caches start invalid; the first render of each bank fills all cells. */
 memset(bitmap_pixels,255,24);
 for(u8 buffer=0;buffer<2;buffer++){
  u16 base=(u16)buffer*FRAME_STRIDE;
  for(u8 row=0;row<17;row++)spi_write(base+MAP_OFFSET+(u16)row*24,bitmap_pixels,24);
  memset(bitmap_pixels,OFF_SCREEN,OBJECT_BYTES);bitmap_pixels[OBJECT_BYTES-1]=0;
  spi_write(base+COVER_OFFSET,bitmap_pixels,OBJECT_BYTES);
 }
 bitmap_front=0;bitmap_pending=0;
 SetUserPreVsyncCallback(bitmap_commit);
}
/* Goal bit 4 pins a manual view; bit 7 means no aiming cue was drawn.
 * Drag bit 7 defers a right click, bit 6 marks a consumed camera gesture,
 * and the low six bits retain sub-step mouse motion. One byte of new SRAM. */
u32 Pool_ViewInput(u32 input){
 u8 active=!(camera_goal&128) && !bitmap_physics;
 if(active && (input&BTN_SR)){
  if(!(camera_goal&16))camera_goal=16|camera_pose;
  if(input&BTN_UP)camera_goal=20;
  else if(input&BTN_DOWN)camera_goal=4;
  else if((u8)(Pool_VideoClock()-camera_clock)>=6){
   u8 goal=camera_goal&15;
   s16 dx=(s8)(input>>16);
   if((input&BTN_LEFT) || dx<0){if(goal)goal--;}
   else if((input&BTN_RIGHT) || dx>0){if(goal<8)goal++;}
   camera_goal=16|goal;
  }
  camera_drag=0;
  return input&~((u32)0xffff0000UL|BTN_SR|BTN_LEFT|BTN_RIGHT|BTN_UP|BTN_DOWN);
 }
 if(active && (input&POOL_MOUSE_BUTTONS)==POOL_MOUSE_RIGHT){
  if(!(camera_drag&128))camera_drag=128;
  s16 dx=(s8)(input>>16),dy=(s8)(input>>24);
  u8 vertical=dy>(dx<0?-dx:dx) || -dy>(dx<0?-dx:dx);
  s16 motion=(s8)(camera_drag<<2)/4+(vertical?dy:dx);
  if(motion>=8 || motion<=-8){
   if(vertical)camera_goal=motion>0?4:20;
   else{
    s16 goal=((camera_goal&16)?camera_goal&15:camera_pose)+motion/8;
    if(goal<0)goal=0;
    if(goal>8)goal=8;
    camera_goal=16|(u8)goal;
   }
   camera_drag|=64;motion%=8;
  }
  camera_drag=(camera_drag&192)|((u8)motion&63);
  return input&~((u32)0xffff0000UL|POOL_MOUSE_RIGHT);
 }
 if(camera_drag&128){
  if(active && !(input&POOL_MOUSE_BUTTONS) && !(camera_drag&64))input|=POOL_MOUSE_RIGHT;
  camera_drag=0;
 }
 return input;
}
void Pool_RenderBegin(void){
 overlay_count=0;camera_previous=camera_pose;
 u8 now=(u8)Pool_VideoClock();
 if((camera_goal&64) && (u8)(now-camera_clock)>=12){
  if(!camera_pose || camera_pose==8)camera_goal^=32;
  if(camera_goal&32)camera_pose++;else camera_pose--;
  camera_clock=now;
 }else if(!bitmap_physics && !(camera_goal&128) && (u8)(now-camera_clock)>=6){
  u8 goal=camera_goal&15;
  if(camera_pose<goal)camera_pose++;else if(camera_pose>goal)camera_pose--;
  camera_clock=now;
 }
 /* Only a non-animated cue enables camera following for the next frame. */
 camera_goal=(camera_goal&~64)|128;
}
void Pool_RenderEnd(void){
 if(!bitmap_ready)return;
 /* Commit runs at the start of VSync; waiting for scanout to finish here
  * would throw away the CPU window immediately after that commit. */
 while(bitmap_pending){}
 if(camera_goal&64){
  bitmap_balls[0].code=128;shadow_world_y=255;
  Pool_StampBallBlock(0,TABLE_OFF_X+40,TABLE_OFF_Y+36,8);
 }
 for(u16 cell=4*24;cell<16*24;cell++){
  u8 tile=vram[cell]-POOL_TILE_BASE;
  if(tile>=POOL_TILE_STATIC_RACK_0 && tile<=POOL_TILE_STATIC_RACK_17){
   static const u8 rack[15][3] PROGMEM={
    {136,40,1},{143,36,9},{143,44,2},{150,32,10},{150,40,8},
    {150,48,3},{157,28,4},{157,36,11},{157,44,12},{157,52,5},
    {164,24,13},{164,32,6},{164,40,14},{164,48,15},{164,56,7}
   };
   for(u8 j=0;j<15;j++){
    u8 x=pgm_read_byte(&rack[j][0]),y=pgm_read_byte(&rack[j][1]),n=pgm_read_byte(&rack[j][2]);
    Pool_LoadBallFrame4bpp(j+1,0,n,0,8,8);
    Pool_StampBallBlock(j+1,x+TABLE_OFF_X-4,y+TABLE_OFF_Y-4,8);
   }
   break;
  }
 }
 u16 started=Pool_VideoClock();
 u8 map_row[24],order[16];sort_balls(order);
 u8 back=bitmap_front^1;
 u16 base=(u16)back*FRAME_STRIDE;
 if(!bitmap_physics)bitmap_physics_cached[0]=bitmap_physics_cached[1]=0;
 u8 table_cached=bitmap_physics && bitmap_physics_cached[back];
 clear_dirty();
 spi_read(base+COVER_OFFSET,bitmap_pixels,OBJECT_BYTES);
 u8 view=camera_pose|(camera_goal&64);
 u8 previous=bitmap_pixels[OBJECT_BYTES-2];
 if(previous!=view)
  for(u8 row=((previous^view)&64)?0:4;row<(((previous^view)&64)?17:16);row++)mark_range(0,23,row);
 for(u8 i=0;i<16;i++){
  const u8* old=bitmap_pixels+(u16)i*3;
  struct BitmapBall* ball=&bitmap_balls[i];
  if(old[0]!=ball->x || old[1]!=ball->y || old[2]!=ball->code){
   mark_object(old[0],old[1]);mark_object(ball->x,ball->y);
  }
 }
 u8 old_count=bitmap_pixels[OBJECT_BYTES-1];
 if(old_count>OVERLAY_STAGE_COUNT)old_count=0;
 for(u8 i=0;i<OVERLAY_STAGE_COUNT;i++){
  const u8* old=bitmap_pixels+16*3+(u16)i*4;
  struct SpriteStruct* obj=&overlay_stage[i];
  u8 was=i<old_count,now=i<overlay_count;
  if(was!=now || (now && (old[0]!=obj->x || old[1]!=obj->y || old[2]!=obj->tileIndex || old[3]!=obj->flags))){
   if(was)mark_object(old[0],old[1]);
   if(now)mark_object(obj->x,obj->y);
  }
 }
 u8 left_dirty=0,changed_frame=0;
 for(u8 ty=0;ty<17;ty++){
  u8 changed=0;
  /* The caller guarantees the ROM table map is unchanged during physics.
   * HUD/footer rows are still compared every frame; pause/setup invalidate
   * both banks before placement guides or a static rack can alter the map. */
  if(!table_cached || ty<4 || ty==16){
   spi_read(base+MAP_OFFSET+(u16)ty*24,map_row,24);
   for(u8 tx=0;tx<24;tx++){
    u16 cell=(u16)ty*24+tx;
    if(vram[cell]!=map_row[tx]){
     u8 current=vram[cell]-POOL_TILE_BASE,old=map_row[tx]-POOL_TILE_BASE;
     if(ty<4 || ty==16 || current==POOL_TILE_HUD || current>=POOL_FONT_TILE_BASE || old==POOL_TILE_HUD || old>=POOL_FONT_TILE_BASE)mark_range(tx,tx,ty);
     map_row[tx]=vram[cell];changed=1;
    }
   }
  }
  u16 mask=(u16)dirty[ty*2]|((u16)dirty[ty*2+1]<<8);
  u8 group=0;
  while(mask){
   while(!(mask&1)){mask>>=1;group++;}
   u8 first=group*2;
   do{mask>>=1;group++;}while(mask&1);
   u8 last=group*2-1;
   changed_frame=1;
   if(first<3 && ty>=4 && ty<16)left_dirty=1;
   render_span(base,ty,first,last,order);
  }
  if(changed)spi_write(base+MAP_OFFSET+(u16)ty*24,map_row,24);
 }
 bitmap_left_dirty=left_dirty;
 if(bitmap_physics)bitmap_physics_cached[back]=1;
 if(!changed_frame){gBitmapRenderFields=Pool_VideoClock()-started;return;}
 spi_write(base+COVER_OFFSET,bitmap_balls,sizeof bitmap_balls);
 spi_write(base+COVER_OFFSET+sizeof bitmap_balls,overlay_stage,sizeof overlay_stage);
 spi_write(base+COVER_OFFSET+OBJECT_BYTES-2,&view,1);
 spi_write(base+COVER_OFFSET+OBJECT_BYTES-1,&overlay_count,1);
 gBitmapRenderFields=Pool_VideoClock()-started;
 __asm__ __volatile__("" ::: "memory");bitmap_pending=1;
}
void Pool_RenderProcess(void){}
void Pool_BitmapPhysicsBackground(u8 active){bitmap_physics=active;}
void Pool_PracticeTransfer(void* data,u16 size,u16 offset,u8 load){
 u8* p=data;
 while(size){
  u8 n=size>32?32:(u8)size;
  if(load)spi_read(0x8000U+offset,p,n);
  else spi_write(0x8000U+offset,p,n);
  p+=n;offset+=n;size-=n;
 }
}
u8 Pool_RenderLastRamTiles(void){return 0;}
u8 Pool_RenderPeakRamTiles(void){return 0;}
u8 Pool_RenderRejectedSprites(void){return 0;}
void Pool_HideBall(u8 i){if(i<16)bitmap_balls[i].x=OFF_SCREEN;}
void Pool_SetBallMotionPriority(u8 i,u8 moving){(void)i;(void)moving;}
void Pool_LoadBallRamTiles4bpp(u8 i,const u8* p,u8 frame){(void)i;(void)p;(void)frame;}
void Pool_StampBallBlock(u8 i,s16 x,s16 y,u8 frame){
 (void)frame;if(i>=16)return;
 s16 wx=x+4-TABLE_OFF_X,wy=y+4-TABLE_OFF_Y,sx,sy;
 s16 lift=shadow_world_y==255?0:(s16)shadow_world_y-wy;
 wy+=lift;project(wx,wy,&sx,&sy);sy-=lift;
 u8 visible=bitmap_balls[i].code>>4;
 s16 d=400-wy;if(d<128)d=128;
 u8 size=((u16)visible*264+d/2)/d;if(size<2)size=2;if(size>7)size=7;
 sx-=size/2;sy-=size-1;
 if(sx<0 || sy<32 || sx>184 || sy>120){bitmap_balls[i].x=OFF_SCREEN;return;}
 bitmap_balls[i].x=sx;bitmap_balls[i].y=sy;
 bitmap_balls[i].code=(size<<4)|(bitmap_balls[i].code&15);
}

void Pool_DrawBallShadow(s16 x,s16 y,u8 size){(void)x;(void)size;shadow_world_y=y+2-TABLE_OFF_Y;}
static struct SpriteStruct* alloc_overlay(void){
 if(overlay_count>=OVERLAY_STAGE_COUNT)return 0;
 return &overlay_stage[overlay_count++];
}
static u8 font_index(char c){if(c>='A'&&c<='Z')return c-'A';if(c>='0'&&c<='9')return c-'0'+26;if(c=='.')return 36;if(c=='-')return 37;return 255;}
u8 Pool_LoadBallFrame4bpp(u8 ball_id, u8 ball_kind, u8 ball_number,
	u8 frame_key, u8 frame_px, u8 visible_px){
 (void)ball_kind;(void)frame_key;shadow_world_y=255;
 if(ball_id>=16 || frame_px!=8)return 0;
 bitmap_balls[ball_id].code=(visible_px<<4)|(ball_number&15);
 return 1;
}

void Pool_DrawAimDot(s16 x, s16 y, u8 color_idx){
	struct SpriteStruct* s;
	u8 dx,dy;
 if(y>=32)project(x-TABLE_OFF_X,y-TABLE_OFF_Y,&x,&y);
	(void)color_idx;
	if(x<0 || y<0 || x>=SCR_W_PX || y>=SCR_H_PX) return;
	s=alloc_overlay();
	if(!s) return;
	dx=(u8)x&7;
	dy=(u8)y&7;
	s->x=x-(dx==7);
	s->y=y-(dy==7);
	s->tileIndex=POOL_M13_AIM_DOT_BASE;
	s->flags=SPRITE_BANK3;
}

void Pool_DrawGhostCue(const u8* pixels_4bpp, s16 sx, s16 sy, u8 size_px){
	struct SpriteStruct* s;
	(void)pixels_4bpp; (void)size_px;
 if(sy>=32 && vram[6*24+1]!=POOL_TILE_BASE+POOL_TILE_HUD){
  project(sx+4-TABLE_OFF_X,sy+4-TABLE_OFF_Y,&sx,&sy);sx-=4;sy-=6;
 }
	if(sx<=-8 || sy<=-8 || sx>=SCR_W_PX || sy>=SCR_H_PX) return;
	s=alloc_overlay();
	if(!s) return;
	if(sx<0) sx=0;
	if(sy<0) sy=0;
	if(sx>SCR_W_PX-8) sx=SCR_W_PX-8;
	if(sy>SCR_H_PX-8) sy=SCR_H_PX-8;
	s->x=(u8)sx;
	s->y=(u8)sy;
	s->tileIndex=POOL_M13_GHOST_TILE;
	s->flags=(u8)(SPRITE_BANK3|OVERLAY_CRITICAL_FLAG);
}


#if POOL_DRAW_CUE_STICK
static void stage_cue_segment(s16 center_x, s16 center_y, u8 tile, u8 critical){
	struct SpriteStruct* s;
	project(center_x-TABLE_OFF_X,center_y-TABLE_OFF_Y,&center_x,&center_y);
	s16 x=(s16)(center_x-4);
	s16 y=(s16)(center_y-4);
	if(x<0 || y<0 || x>SCR_W_PX-8 || y>SCR_H_PX-8) return;
	s=alloc_overlay();
	if(!s) return;
	s->x=(u8)x;
	s->y=(u8)y;
	s->tileIndex=tile;
	s->flags=(u8)(SPRITE_BANK3|(critical?OVERLAY_CRITICAL_FLAG:0));
}
#endif

void Pool_DrawCueStick(s16 cue_x, s16 cue_y, u16 angle_deg,
	u8 pullback_px, u8 critical){
#if POOL_DRAW_CUE_STICK
	u8 bin;
	u8 shaft_bin;
	s16 c,st;
	s16 d1,d2;
	s16 x1,y1,x2,y2;
	angle_deg%=360U;
	bin=(u8)(((u32)angle_deg*16UL+180UL)/360UL);
	if(bin>=POOL_M13_CUE_TIP_FRAMES) bin=0;
	shaft_bin=(u8)(bin&(POOL_M13_CUE_SHAFT_FRAMES-1));
	c=(s16)pgm_read_word(&pool_cos360_q15[angle_deg]);
	st=(s16)pgm_read_word(&pool_cos360_q15[(angle_deg+90U)%360U]);
 if(critical)camera_pose=camera_previous;
 if(!critical && !(camera_goal&16)){
  u8 goal=((s32)st+36864L)>>13,old=camera_goal&15;
  /* Two-pose hysteresis keeps precision corrections from rocking the view. */
  camera_goal=(goal>old+1 || old>goal+1)?goal:old;
 }else if(!critical)camera_goal&=~128;
 if(!critical)Pool_DrawHudText_P(8,16,(camera_goal&16)?PSTR("R DOWN AUTO"):PSTR("R OR RMB DRAG"));

	/* Segment one carries the chalked tip and stops just short of the cue ball.
	 * Segment two extends the butt without requiring a 16x8 metasprite format.
	 */
	d1=(s16)(BALL_RADIUS+4U+pullback_px);
	d2=(s16)(d1+7);
	x1=(s16)(cue_x-(((s32)c*d1)>>15));
	y1=(s16)(cue_y-(((s32)st*d1)>>15));
	x2=(s16)(cue_x-(((s32)c*d2)>>15));
	y2=(s16)(cue_y-(((s32)st*d2)>>15));
	stage_cue_segment(x1,y1,(u8)(POOL_M13_CUE_TIP_BASE+bin),critical);
#if OVERLAY_STAGE_COUNT >= 6
	stage_cue_segment(x2,y2,(u8)(POOL_M13_CUE_SHAFT_BASE+shaft_bin),critical);
#else
	(void)x2; (void)y2; (void)shaft_bin;
#endif
#else
	(void)cue_x; (void)cue_y; (void)angle_deg; (void)pullback_px; (void)critical;
#endif
}

void Pool_DrawHudText(u8 x_tile, u8 y_tile, const char* text){
 if(y_tile<4 || y_tile==16)x_tile+=3;
	while(*text && x_tile<MODE84_VRAM_W){
		u8 gi=font_index(*text++);
		if(gi==0xff) vram[PoolVramIndex(x_tile,y_tile)]=
			(u8)(POOL_TILE_BASE+POOL_TILE_HUD);
		else vram[PoolVramIndex(x_tile,y_tile)]=
			(u8)(POOL_TILE_BASE+POOL_FONT_TILE_BASE+gi);
		x_tile++;
	}
}

void Pool_DrawHudText_P(u8 x_tile, u8 y_tile, const char* text){
 if(y_tile<4 || y_tile==16)x_tile+=3;
	u8 ch;
	while(x_tile<MODE84_VRAM_W && (ch=pgm_read_byte(text++))){
		u8 gi=font_index(ch);
		vram[PoolVramIndex(x_tile++,y_tile)]=(u8)(POOL_TILE_BASE+
			(gi==0xff?POOL_TILE_HUD:POOL_FONT_TILE_BASE+gi));
	}
}

void Pool_DrawTitleMenu(u8 selected,u8 race){
 static const char labels[] PROGMEM="LOCAL MATCH\0ONLINE MATCH\0PRACTICE\0RACE\0INSTRUCTIONS";
 const char* label=labels;
 for(u8 i=0;i<selected;i++)while(pgm_read_byte(label++));
 u8 n=0;while(pgm_read_byte(label+n))n++;
 if(selected==3)n=6;
 camera_goal=(camera_goal&32)|192|camera_pose;
 Pool_DrawHudText_P(10,0,PSTR("3D"));
 Pool_DrawHudText_P(0,1,PSTR("BILLIARDS"));
 Pool_DrawHudText_P((18-n)/2,16,label);
 if(selected==3){char number[2]={'1'+race*2,0};Pool_DrawHudText(11,16,number);}
 Pool_DrawStaticRack();
}

#endif /* POOL_SPI_BITMAP */
