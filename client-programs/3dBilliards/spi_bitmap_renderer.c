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
static u8 bitmap_physics,bitmap_physics_cached,bitmap_cache_pose;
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
/* Quarter-turn scanline caches occupy bank one (0x0000..0xcbff).
 * The one-time mesh rasterizer uses 0xd000..0xf3ff there as scratch.
 * Frames and practice snapshots remain in bank zero. */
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
/* Balls occupy their diameter plus the one-row contact shadow. */
static void mark_ball(u8 x,u8 y,u8 code){
 u8 d=code>>4;
 if(x>=192 || y>=136 || !d)return;
 u8 right=(x+d)>>3,bottom=(y+d)>>3;
 if(right>23)right=23;
 if(bottom>16)bottom=16;
 for(u8 row=y>>3;row<=bottom;row++)mark_range(x>>3,right,row);
}
#include "orbit_mesh.inc"
static u8 shadow_world_y;
static s16 orbit_cosine(u8 pose){
 pose&=63;
 if(pose>32)pose=64-pose;
 return pose>16?-(s16)pgm_read_byte(orbit_cos+32-pose):pgm_read_byte(orbit_cos+pose);
}
static u16 orbit_scale(void){
 u8 p=camera_pose&31;
 if(p>16)p=32-p;
 return (u16)pgm_read_byte(orbit_zoom+p)*2;
}
/* Screen projection numerators normally fit in 16 unsigned bits. Keep the
 * exact wide path for off-table overlays instead of paying for it per ball. */
static s16 projection_div(s32 numerator,u16 denominator){
 u32 magnitude=numerator<0?0UL-(u32)numerator:(u32)numerator;
 if(magnitude>65535UL)return numerator/denominator;
 u16 q=(u16)magnitude/denominator;
 return numerator<0?(s16)(0U-q):(s16)q;
}
/* Q7 rotation and integer perspective. The return value is camera depth;
 * physics/world records never pass through this renderer-only transform. */
static u16 project3(s16 x,s16 y,s8 z,s16* sx,s16* sy){
 s16 c=orbit_cosine(camera_pose),sn=orbit_cosine(camera_pose-16);
 x-=88;y-=40;
 s16 rx=(x*c-y*sn)/128,depth=(x*sn+y*c)/128;
 u16 d=512-depth,scale=orbit_scale();
 *sx=96+projection_div((s32)rx*scale,d);
 *sy=78+projection_div(((s32)depth*3-(s16)z*4)*scale,(u16)d*4);
 return d;
}
static void project(s16 x,s16 y,s16* sx,s16* sy){project3(x,y,0,sx,sy);}
static inline __attribute__((always_inline)) void put_pixel(u8 first,u8 last,s16 x,u8 color){
 if(x<first || x>=last)return;
 u8* dst=bitmap_pixels+((x-first)>>1);
 if(x&1)*dst=(*dst&240)|color;else *dst=(*dst&15)|(color<<4);
}
static void fill_span(u8 first,u8 last,s16 x,s16 end,u8 color){
 if(x<first)x=first;
 if(end>last)end=last;
 if(x>=end)return;
 if(x&1)put_pixel(first,last,x++,color);
 u8 pairs=(end-x)>>1;
 memset(bitmap_pixels+((x-first)>>1),(color<<4)|color,pairs);x+=pairs*2;
 if(x<end)put_pixel(first,last,x,color);
}
/* Convex polygons are projected once, clipped to the table band, then painted
 * into SPI RAM. At most five vertices (20 stack bytes), no frame-sized SRAM. */
static void orbit_build_mesh(void){
 memset(bitmap_pixels,0x11,96);
 for(u8 y=32;y<128;y++)spi_write_bank(1,0xd000U+(u16)(y-32)*96,bitmap_pixels,96);
 const s8* mesh=orbit_mesh;
 while(mesh<orbit_mesh+sizeof orbit_mesh){
  u8 n=pgm_read_byte(mesh++),color=pgm_read_byte(mesh++);
  s16 pts[5][2];s16 top=128,bottom=32;
  for(u8 i=0;i<n;i++){
   s16 x=(s8)pgm_read_byte(mesh++)+88,y=(s8)pgm_read_byte(mesh++)+40;
   s8 z=(s8)pgm_read_byte(mesh++);
   project3(x,y,z,pts[i],pts[i]+1);
   if(pts[i][1]<top)top=pts[i][1];
   if(pts[i][1]>bottom)bottom=pts[i][1];
  }
  if(top<32)top=32;
  if(bottom>128)bottom=128;
  for(u8 y=top;y<bottom;y++){
   s16 left=192,right=0;
   for(u8 i=0,j=n-1;i<n;j=i++){
    s16 ax=pts[i][0],ay=pts[i][1],bx=pts[j][0],by=pts[j][1];
    if((ay<=y && by>y) || (by<=y && ay>y)){
     s16 x=ax+(s32)(y-ay)*(bx-ax)/(by-ay);
     if(x<left)left=x;
     if(x>right)right=x;
    }
   }
   if(left<0)left=0;
   if(right>192)right=192;
   if(left>=right)continue;
   u8 first=left&254,last=(right+1)&254;
   u16 address=0xd000U+(u16)(y-32)*96+(first>>1);
   spi_read_bank(1,address,bitmap_pixels,(last-first)>>1);
   fill_span(first,last,left,right,color);
   spi_write_bank(1,address,bitmap_pixels,(last-first)>>1);
  }
 }

}
/* Seventeen quarter-turn raster caches, 96 rows of 32-byte run records.
 * Table symmetry supplies the other quadrants. The camera and live objects
 * still rotate through all 64 angles. This camera-mounted lighting keeps the
 * near apron legible around the entire orbit. */
static void orbit_cache_mesh(void){
 orbit_build_mesh();
 for(u8 y=32;y<128;y++){
  /* The authoring oracle proves a maximum of 25 bytes per row. */
  u8 runs[32]={0},n=1;
  spi_read_bank(1,0xd000U+(u16)(y-32)*96,bitmap_pixels,96);
  u8 previous=bitmap_pixels[0]>>4;
  for(u8 x=1;x<=192;x++){
   u8 pair=x<192?bitmap_pixels[x>>1]:0;
   u8 color=x&1?pair&15:pair>>4;
   if(x==192 || color!=previous){
    runs[n++]=x;runs[n++]=previous;previous=color;
   }
  }
  runs[0]=n;
  spi_write_bank(1,(u16)camera_pose*3072U+(u16)(y-32)*32,runs,32);
 }
}
#ifdef __AVR__
extern void Pool_ExpandOrbitRow(const u8* runs,u8* dst,u8 mirror);
#else
/* Portable oracle/fallback for the cycle-bounded AVR row expander. */
static void Pool_ExpandOrbitRow(const u8* runs,u8* dst,u8 mirror){
 u8 x=0;
 for(u8 i=1;i<runs[0];i+=2)while(x<runs[i]){
  u8 at=mirror?191-x:x,color=runs[i+1];
  if(at&1)dst[at>>1]=(dst[at>>1]&240)|color;
  else dst[at>>1]=(dst[at>>1]&15)|(color<<4);
  x++;
 }
}
#endif
static void flat_background(u8 y,u8 first,u8 last){
 u8 pose=camera_pose&31,mirror=pose>16,runs[32];
 if(mirror)pose=32-pose;
 spi_read_bank(1,(u16)pose*3072U+(u16)(y-32)*32,runs,32);
 if(!first && last==192){Pool_ExpandOrbitRow(runs,bitmap_pixels,mirror);return;}
 u8 start=0;
 for(u8 i=1;i<runs[0];i+=2){
  u8 stop=runs[i],color=runs[i+1];
  s16 x=mirror?192-stop:start,end=mirror?192-start:stop;
  fill_span(first,last,x,end,color);
  start=stop;
 }
}
/* A locked shot reuses one expanded background above the practice snapshot.
 * Preparing it during the cue stroke avoids repeated RLE decoding per ball. */
static void prepare_shot_background(void){
 if(bitmap_cache_pose==camera_pose)return;
 for(u8 y=32;y<128;y++){
  flat_background(y,0,192);
  spi_write(0x9000U+(u16)(y-32)*96,bitmap_pixels,96);
 }
 bitmap_cache_pose=camera_pose;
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
/* Cue records use two screen-space endpoints (flags < 128); other records
 * retain the original 8x8 dot/ghost artwork (flags >= 128). */
static void mark_overlay(const struct SpriteStruct* s){
 if(s->flags&128){mark_object(s->x,s->y);return;}
 u8 left=s->x<s->tileIndex?s->x:s->tileIndex,right=s->x>s->tileIndex?s->x:s->tileIndex;
 u8 top=s->y<s->flags?s->y:s->flags,bottom=s->y>s->flags?s->y:s->flags;
 for(u8 row=top>>3;row<=bottom>>3;row++)mark_range(left>>3,right>>3,row);
}
static void cue_row(u8 first,u8 last,u8 y,const struct SpriteStruct* s){
 s16 x=s->x,yy=s->y,x2=s->tileIndex,y2=s->flags;
 if(y<(yy<y2?yy:y2) || y>(yy>y2?yy:y2))return;
 s16 dx=x2>x?x2-x:x-x2,dy=yy>y2?y2-yy:yy-y2,error=dx+dy;
 s8 stepx=x<x2?1:-1,stepy=yy<y2?1:-1;
 while(1){
  if(yy==y)put_pixel(first,last,x,(x==s->x && yy==s->y)?8:7);
  if(x==x2 && yy==y2)break;
  s16 twice=error*2;
  if(twice>=dy){error+=dy;x+=stepx;}
  if(twice<=dx){error+=dx;yy+=stepy;}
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
 u8 draw_ui=!bitmap_physics || ty<4 || ty>=16;
 if(draw_ui && ty>=4 && ty<16){
  draw_ui=0;
  for(u8 tx=first_tile;tx<=last_tile;tx++){
   u8 index=vram[(u16)ty*24+tx]-POOL_TILE_BASE;
   if(index==POOL_TILE_HUD || index>=POOL_FONT_TILE_BASE){draw_ui=1;break;}
  }
 }
 for(u8 row=0;row<8;row++){
  u8 y=ty*8+row;
  if(ty>=4 && ty<16){
   if(bitmap_cache_pose==camera_pose)spi_read(0x9000U+(u16)(y-32)*96+(first>>1),bitmap_pixels,(last-first)>>1);
   else flat_background(y,first,last);
  }
  else memset(bitmap_pixels,0x11,(last-first)>>1);
  u8 title_font=(camera_previous&64) && (ty==1 || ty==2);
  if(draw_ui)for(u8 tx=first_tile;tx<=last_tile;tx++){
   u8 index=title_font?(tx>=5 && tx<23?vram[24+3+((tx-5)>>1)]-POOL_TILE_BASE:POOL_TILE_HUD):vram[(u16)ty*24+tx]-POOL_TILE_BASE;
   /* Menus, name cards and HUD remain screen aligned and legible. */
   if(title_font || ty<4 || ty==16 || index==POOL_TILE_HUD || index>=POOL_FONT_TILE_BASE){
    u8* dst=bitmap_pixels+(tx-first_tile)*4;
    if(index>=POOL_FONT_TILE_BASE){
     u8 bits=pgm_read_byte(PoolTableTiles+288U+(u16)(index-POOL_FONT_TILE_BASE)*8+(title_font?(y-8)>>1:row));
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
  if((camera_previous&64) && ty==16){
   u8 w=(row==1 || row==6)?1:(row==2 || row==5)?3:0;
   for(u8 i=0;i<w;i++)put_pixel(first,last,30-w/2+i,8);
  }
  for(u8 i=0;i<count;i++){
   const struct BitmapBall* ball=&bitmap_balls[visible[i]];
   if((u8)(y-ball->y)<8)flat_ball_row(first,last,y,ball);
  }
  for(u8 i=0;i<overlay_count;i++){
   struct SpriteStruct* obj=&overlay_stage[i];
   if(!(obj->flags&128))cue_row(first,last,y,obj);
   else if((u8)(y-obj->y)<8)blit_row(first,last,y,obj->x,obj->y,bank_source(obj->flags)+(u16)(obj->tileIndex-48)*32,0);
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
 for(camera_pose=0;camera_pose<17;camera_pose++)orbit_cache_mesh();
 bitmap_cache_pose=255;camera_pose=camera_previous=0;camera_goal=128;camera_clock=(u8)Pool_VideoClock();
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
/* Goal bit 6 pins a manual view; bit 7 means no aiming cue was drawn.
 * Drag bit 7 defers a right click, bit 6 marks a consumed camera gesture,
 * and the low six bits retain sub-step mouse motion. One byte of new SRAM. */
u32 Pool_ViewInput(u32 input){
 u8 active=!(camera_goal&128) && !bitmap_physics;
 if(active && (input&BTN_SR)){
  if(!(camera_goal&64))camera_goal=64|camera_pose;
  if(input&BTN_UP)camera_goal=64;
  else if(input&BTN_DOWN)camera_goal=0;
  else if((u8)(Pool_VideoClock()-camera_clock)>=6){
   u8 goal=camera_goal&63;
   s16 dx=(s8)(input>>16);
   if((input&BTN_LEFT) || dx<0){goal=(goal-1)&63;}
   else if((input&BTN_RIGHT) || dx>0){goal=(goal+1)&63;}
   camera_goal=64|goal;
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
   if(vertical)camera_goal=motion>0?0:64;
   else{
    s16 goal=((camera_goal&64)?camera_goal&63:camera_pose)+motion/8;
    camera_goal=64|((u8)goal&63);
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
/* The projected table is already in the SPI cache. Its logical map only
 * distinguishes screen-space UI from world-space overlays. */
void Pool_DrawFlatTable(void){
 memset(vram,POOL_TILE_BASE+POOL_TILE_HUD,sizeof vram);
 memset(vram+4*24,POOL_TILE_BASE+POOL_TILE_FELT,12*24);
}
void Pool_RenderBegin(void){
 overlay_count=0;
 u8 title=camera_previous&64;camera_previous=camera_pose;
 u8 now=(u8)Pool_VideoClock();
 if(title && (u8)(now-camera_clock)>=12){
  camera_pose=(camera_pose+1)&63;
  camera_clock+=12;
  if((u8)(now-camera_clock)>=12)camera_clock=now;
 }else if(!bitmap_physics && !(camera_goal&128) && (u8)(now-camera_clock)>=6){
  u8 delta=(camera_goal-camera_pose)&63;
  if(delta){
   camera_pose=(camera_pose+(delta<32?1:63))&63;
   camera_clock+=6;
   if((u8)(now-camera_clock)>=6)camera_clock=now;
  }
 }
 camera_goal|=128;
}

void Pool_RenderEnd(void){
 if(!bitmap_ready)return;
 /* Commit runs at the start of VSync; waiting for scanout to finish here
  * would throw away the CPU window immediately after that commit. */
 while(bitmap_pending){}
 u16 started=Pool_VideoClock();
 u8 map_row[24],order[16];sort_balls(order);
 u8 back=bitmap_front^1;
 u16 base=(u16)back*FRAME_STRIDE;
 if(!bitmap_physics)bitmap_physics_cached=0;
 u8 table_cached=bitmap_physics && (bitmap_physics_cached&(1<<back));
 clear_dirty();
 spi_read(base+COVER_OFFSET,bitmap_pixels,OBJECT_BYTES);
 u8 view=camera_pose|(camera_previous&64);
 u8 previous=bitmap_pixels[OBJECT_BYTES-2];
 if(previous!=view){
  for(u8 row=((previous^view)&64)?0:4;row<(((previous^view)&64)?17:16);row++){
   dirty[row*2]=255;dirty[row*2+1]=15;
  }
 }
 /* A camera change already invalidates every possible ball pixel. */
 if(previous==view)for(u8 i=0;i<16;i++){
  const u8* old=bitmap_pixels+(u16)i*3;
  struct BitmapBall* ball=&bitmap_balls[i];
  if(old[0]!=ball->x || old[1]!=ball->y || old[2]!=ball->code){
   mark_ball(old[0],old[1],old[2]);mark_ball(ball->x,ball->y,ball->code);
  }
 }
 u8 old_count=bitmap_pixels[OBJECT_BYTES-1];
 if(old_count>OVERLAY_STAGE_COUNT)old_count=0;
 for(u8 i=0;i<OVERLAY_STAGE_COUNT;i++){
  const u8* old=bitmap_pixels+16*3+(u16)i*4;
  struct SpriteStruct* obj=&overlay_stage[i];
  u8 was=i<old_count,now=i<overlay_count;
  if(was!=now || (now && (old[0]!=obj->x || old[1]!=obj->y || old[2]!=obj->tileIndex || old[3]!=obj->flags))){
   if(was)mark_overlay((const struct SpriteStruct*)old);
   if(now)mark_overlay(obj);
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
 if(bitmap_physics)bitmap_physics_cached|=1<<back;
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
 (void)frame;
 if(i>=16)return;
 s16 wx=x+4-TABLE_OFF_X,wy=y+4-TABLE_OFF_Y,sx,sy;
 s16 lift=shadow_world_y==255?0:(s16)shadow_world_y-wy;
 wy+=lift;u16 d=project3(wx,wy,lift,&sx,&sy);
 u8 visible=bitmap_balls[i].code>>4;
 u8 size=((u16)visible*orbit_scale()+d/2)/d;
 if(size<3)size=3;
 if(size>7)size=7;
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
static u8 font_index(char c){if(c>='A'&&c<='Z')return c-'A';
 if(c>='0'&&c<='9')return c-'0'+26;
 if(c=='.')return 36;
 if(c=='-')return 37;
 return 255;}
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


void Pool_DrawCueStick(s16 cue_x, s16 cue_y, u16 angle_deg,
	u8 pullback_px, u8 critical){
#if POOL_DRAW_CUE_STICK
	s16 c,st;
	s16 d1,d2;
	s16 x1,y1,x2,y2;
	angle_deg%=360U;
	c=(s16)pgm_read_word(&pool_cos360_q15[angle_deg]);
	st=(s16)pgm_read_word(&pool_cos360_q15[(angle_deg+90U)%360U]);
 if(!(camera_previous&64)){
 if(critical){camera_pose=camera_previous&63;prepare_shot_background();}
 if(!critical && !(camera_goal&64)){
  u8 goal=(u8)(((s32)st+4096L)/8192)&63,old=camera_goal&63;
  u8 delta=(goal-old)&63;
  camera_goal=(delta>1 && delta<63)?goal:old;
 }else if(!critical)camera_goal&=~128;
 if(!critical)Pool_DrawHudText_P(8,16,(camera_goal&64)?PSTR("R DOWN AUTO"):PSTR("R OR RMB DRAG"));

 }

 /* Project both ends of a world-space cue, rather than rotating a screen
  * sprite. Its angle and foreshortening now agree from every side. */
 d1=BALL_RADIUS+pullback_px;d2=d1+22;
 x1=cue_x-(((s32)c*d1)>>15);y1=cue_y-(((s32)st*d1)>>15);
 x2=cue_x-(((s32)c*d2)>>15);y2=cue_y-(((s32)st*d2)>>15);
 project3(x1-TABLE_OFF_X,y1-TABLE_OFF_Y,2,&x1,&y1);
 project3(x2-TABLE_OFF_X,y2-TABLE_OFF_Y,2,&x2,&y2);
 if((x1<0 && x2<0) || (x1>=192 && x2>=192) || (y1<32 && y2<32) || (y1>=128 && y2>=128))return;
 if(x1<0)x1=0;
 if(x1>191)x1=191;
 if(x2<0)x2=0;
 if(x2>191)x2=191;
 if(y1<32)y1=32;
 if(y1>127)y1=127;
 if(y2<32)y2=32;
 if(y2>127)y2=127;
 struct SpriteStruct* line=alloc_overlay();
 if(!line)return;
 *line=(struct SpriteStruct){x1,y1,x2,y2};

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
 camera_previous|=64;camera_goal=128|camera_pose;
 Pool_DrawHudText_P(10,0,PSTR("3D"));
 Pool_DrawHudText_P(0,1,PSTR("BILLIARDS"));
 Pool_DrawHudText_P((18-n)/2,16,label);
 if(selected==3){char number[2]={'1'+race*2,0};Pool_DrawHudText(11,16,number);}
}

#endif /* POOL_SPI_BITMAP */
