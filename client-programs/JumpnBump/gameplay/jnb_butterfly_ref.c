/* Maintained scalar reference for the game-only, last-drawn decoration pass.
 * The production build assembles its checked-in AVR emission, never this C.
 * Rabbits and foreground are complete before this function is entered. */
#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
#include "../data/butterflies.inc"
extern uint8_t camera_px,camera_py,jnb_frame_counter,jnb_un_stage;
extern uint8_t rcproam_vm_ram_tile_used,rcproam_vm_row_stream[],rcproam_vm_row_start[];
extern uint8_t m18_raster_run_count,rcproam_vm_ram_tiles[];
volatile uint8_t jnb_butterfly_drawn;
extern uint8_t JnbPrepLinesLeft(void);
extern void JnbRefreshHotHeads(void);
extern void JnbFetchBackgroundRows(uint16_t,uint8_t,uint8_t,uint8_t *);
extern void JnbButterflyAdvance(uint8_t *);
extern void SpiRamReadInto(uint8_t,uint16_t,void *,uint16_t);
extern void SpiRamWriteFrom(uint8_t,uint16_t,const void *,uint16_t);

/* Return an existing cell, or the insertion point before the next cell/end.
 * prev is previous column+1, so the encoded gap is simply col-prev. */
static uint8_t *find_cell(uint8_t run,uint8_t col,uint8_t *prev){
 uint8_t *p=rcproam_vm_row_stream;
 while(run--){while(*p!=255)p+=2;p+=2;}
 *prev=0;
 while(*p!=255 && (uint8_t)(*prev+*p)<col){*prev+=*p+1;p+=2;}
 return p;
}
static __attribute__((noinline)) uint8_t run_at(uint8_t sy){
 uint8_t r=0;while((uint8_t)(r+1)<m18_raster_run_count && rcproam_vm_row_start[r+1]<=sy)r++;
 return r;
}
void JnbButterflies(uint8_t length){
 jnb_butterfly_drawn=0;
 if(jnb_un_stage!=3 || rcproam_vm_ram_tile_used==36)return;
 uint8_t dirty=0;
 do{
  const uint8_t b=0;
  uint8_t state[20];SpiRamReadInto(0,0xd0b0,state,20);
  JnbButterflyAdvance(state);SpiRamWriteFrom(0,0xd0b0,state,20);
  uint8_t phase=state[16];
  uint16_t wx=state[1]|(uint16_t)state[2]<<8;
  uint8_t tx=wx>>3,fx=wx&7,wy=state[8];
  int16_t sy=(int16_t)wy-camera_py;
  uint8_t col=tx-(camera_px>>3);
  /* Avoid the special two-cell edge patch and keep decorations out of HUD. */
  if(col<2 || col>28 || sy<0 || sy>152 || JnbPrepLinesLeft()<16)continue;
  uint8_t tile[4],missing=0,nx=fx?2:1,ny=(wy&7)?2:1;
  uint8_t row=wy&248;
  for(uint8_t y=0;y<ny;y++)for(uint8_t x=0;x<nx;x++){
   uint8_t prev,r=run_at(y?((int16_t)row+8-camera_py):(sy-(wy&7)<0?0:sy-(wy&7)));
   uint8_t *p=find_cell(r,col+x,&prev);
   uint8_t id=(*p!=255 && (uint8_t)(prev+*p)==(uint8_t)(col+x))?p[1]:255;
   tile[y*2+x]=id;missing+=id==255;
  }
  if((uint8_t)(rcproam_vm_ram_tile_used+missing)>36)continue;
  /* Preflight is complete: from here the entire butterfly can be committed. */
  for(uint8_t y=0;y<ny;y++)for(uint8_t x=0;x<nx;x++)if(tile[y*2+x]==255){
   uint8_t prev,r=run_at(y?((int16_t)row+8-camera_py):(sy-(wy&7)<0?0:sy-(wy&7)));
   uint8_t *p=find_cell(r,col+x,&prev),gap=col+x-prev;
   if(*p!=255)*p-=gap+1;
   memmove(p+2,p,length-(uint8_t)(p-rcproam_vm_row_stream));length+=2;
   uint8_t id=rcproam_vm_ram_tile_used++;p[0]=gap;p[1]=id;tile[y*2+x]=id;dirty=1;
   JnbFetchBackgroundRows((uint16_t)(row+y*8)*88+(uint16_t)(tx+x)*2,0,8,rcproam_vm_ram_tiles+(uint16_t)id*64);
  }
  uint8_t frame=phase&127;if(frame>=6)frame=10-frame;
  for(uint8_t y=0;y<8;y++){
   const uint8_t *src=jnb_butterfly_bits+frame*16+y*2;
   uint16_t bits=(uint16_t)pgm_read_byte(src)<<8|pgm_read_byte(src+1);
   uint8_t yy=(wy&7)+y;
   for(uint8_t x=0;x<8;x++,bits<<=2){
    uint8_t c=bits>>14;if(!c)continue;
    uint8_t xx=fx+((phase&128)?7-x:x),id=tile[(yy>>3)*2+(xx>>3)];
    rcproam_vm_ram_tiles[(uint16_t)id*64+(yy&7)*8+(xx&7)]=pgm_read_byte(jnb_butterfly_palettes+(b*6+frame)*4+c);
   }
  }
  jnb_butterfly_drawn|=1<<b;
 }while(0);
 if(dirty)JnbRefreshHotHeads();
}
