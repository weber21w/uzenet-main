#include <stdint.h>
#include <avr/pgmspace.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
#include "background_visitors_data.inc"
struct Arena {u8 before[8],v[460],middle[8],bits[58],after[8];};
struct Arena arena[2] __attribute__((section(".bss.bg_visitors")));
__asm__(".global vram\n.set vram,arena+8\n.global joust_native_tile_scratch\n.set joust_native_tile_scratch,arena+476");
u8 free_tile_index;
volatile u8 visitors_result,visitors_error,visitors_marker,visitors_kind;
volatile uint32_t visitors_case;
static u8 reference;
static u16 target;
static u8 old_tile;
struct Callback {u8 kind,a,b,c,free_before,old;u16 recipe;};
static struct Callback cb[2];
extern u8 JoustMapBackground(u8),RefMapBackground(u8);
extern void JoustPutBackgroundTile(void *,u8,u8,u8),RefTile(void *,u8,u8,u8);
extern void JoustMarkBackgroundTile(void *,u8,u8,u8),RefMark(void *,u8,u8,u8);
extern void JoustPutBackgroundSpan(void *,u8,u8,u8,u8),RefSpan(void *,u8,u8,u8,u8);
/* Make callback clobber assumptions visible. r1 and callee-saved registers
 * keep their normal AVR ABI meaning; everything else is deliberately trashed. */
static inline void clobber(void){
 __asm__ volatile("ldi r18,165\n\tmov r0,r18\n\tldi r19,61\n\tldi r20,237\n\tldi r21,116\n\tldi r22,31\n\tldi r23,186\n\tldi r24,205\n\tldi r25,53\n\tldi r26,218\n\tldi r27,72\n\tldi r30,242\n\tldi r31,24\n\t":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
void JoustPatchBackground(u8 slot,const u8 *recipe){
 struct Callback *c=cb+reference;c->kind=1;c->a=slot;c->recipe=(u16)recipe;
 c->b=pgm_read_byte(recipe);c->c=pgm_read_byte(recipe+3);c->free_before=free_tile_index;c->old=arena[reference].v[target];
 if(c->old!=old_tile)visitors_error=5;
 clobber();
}
void JoustLavaEdge(u8 x,u8 y,u8 height){
 struct Callback *c=cb+reference;c->kind=2;c->a=x;c->b=y;c->c=height;c->free_before=free_tile_index;
 clobber();
}
#define MARK(n) do{__asm__ volatile("":::"memory");visitors_marker=(n);__asm__ volatile("":::"memory");}while(0)
static u8 verify(u8 got,u8 want,u8 free_after){
 if(got!=want || free_after!=free_tile_index || memcmp(arena,arena+1,sizeof arena[0]) || memcmp(cb,cb+1,sizeof cb[0]))return 0;
 for(u8 k=0;k<8;k++)if(arena[0].before[k]!=0xa6 || arena[0].middle[k]!=0xa6 || arena[0].after[k]!=0xa6)return 0;
 return !visitors_error;
}
static u8 run(u8 kind,u8 x,u8 y,u8 tile,u8 right){
 memset(cb,0,sizeof cb);target=(u16)y*20+x;old_tile=y<23?arena[0].v[target]:0;
 u8 before=tile*17+y;free_tile_index=before;reference=0;u8 got=0,want=0;
 MARK(1);
 if(kind==0)got=JoustMapBackground(tile);
 else if(kind==1)JoustPutBackgroundTile((void *)0xbeef,x,y,tile);
 else if(kind==2)JoustMarkBackgroundTile((void *)0xbeef,x,y,tile);
 else JoustPutBackgroundSpan((void *)0xbeef,x,right,y,tile);
 MARK(2);
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero){visitors_error=1;return 0;}
 u8 after=free_tile_index;free_tile_index=before;reference=1;
 MARK(3);
 if(kind==0)want=RefMapBackground(tile);
 else if(kind==1)RefTile((void *)0xbeef,x,y,tile);
 else if(kind==2)RefMark((void *)0xbeef,x,y,tile);
 else RefSpan((void *)0xbeef,x,right,y,tile);
 MARK(4);
 visitors_case++;return verify(got,want,after);
}
int main(void){
 memset(arena,0xa6,sizeof arena);
 visitors_kind=0;
 for(u16 t=0;t<256;t++)if(!run(0,0,0,t,0))goto fail;
 for(visitors_kind=1;visitors_kind<=2;visitors_kind++)for(u16 y=0;y<256;y++)for(u16 t=0;t<256;t++){
  u8 x=(t+y*3)%20;
  if(visitors_kind==2 && y<23){u16 cell=y*20+x;arena[0].bits[cell>>3]=arena[1].bits[cell>>3]=t*29+y;}
  if(!run(visitors_kind,x,y,t,0))goto fail;
 }
 visitors_kind=3;
 static const u8 ys[]={0,1,11,22,23,255},tiles[]={0,22,23,84,159,160,223,224,255};
 for(u8 row=0;row<sizeof ys;row++)for(u8 ink=0;ink<sizeof tiles;ink++)for(u8 left=0;left<20;left++)for(u8 right=left?left-1:0;right<20;right++)
  if(!run(3,left,ys[row],tiles[ink],right))goto fail;
 for(u16 t=0;t<256;t++)if(!run(3,0,t%23,t,19))goto fail;
 visitors_result=0xa5;for(;;){}
fail:if(!visitors_error)visitors_error=2;visitors_result=0x5a;for(;;){}
}
