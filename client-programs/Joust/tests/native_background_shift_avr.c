#include <stdint.h>
#include <avr/pgmspace.h>
#include <string.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;
#include "background_shift_data.inc"
struct Arena {u8 before[8],v[460],middle[8],tiles[1024],after[8];};
struct Arena arena[2] __attribute__((section(".bss.shake_arena")));
__asm__(".global vram\n.set vram,arena+8\n.global ram_tiles\n.set ram_tiles,arena+476");
u8 free_tile_index;
volatile u8 shake_result,shake_error,shake_marker;
volatile u16 shake_case;
static u8 reference,ncalls[2],cursor,row;
static s8 step;
struct Trace {u8 kind,a,b,c,d;};
static struct Trace trace[2][40];
extern void JoustShiftBackground(void *,u8,u8,u8,s8),RefShiftBackground(void *,u8,u8,u8,s8);
extern void RealShiftTile(u8 *,const u8 *,u8);
static inline void clobber(void){
 __asm__ volatile("ldi r18,165\n\tmov r0,r18\n\tldi r19,61\n\tldi r20,237\n\tldi r21,116\n\tldi r22,31\n\tldi r23,186\n\tldi r24,205\n\tldi r25,53\n\tldi r26,218\n\tldi r27,72\n\tldi r30,242\n\tldi r31,24\n\t":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
void CopyTileToRam(u8 tile,u8 slot){
 struct Trace *t=&trace[reference][ncalls[reference]++];
 t->kind=0;t->a=tile;t->b=slot;t->c=free_tile_index;t->d=arena[reference].v[(u16)row*20+cursor];
 if(slot>=32 || t->d!=(u8)(tile|128) || free_tile_index!=(u8)(slot+1)){shake_error=3;return;}
 for(u8 n=0;n<32;n++)arena[reference].tiles[(u16)slot*32+n]=pgm_read_byte(JoustUzeboxTileBankBg+(u16)tile*32+n);
 clobber();
}
void JoustShiftTile(u8 *out,const u8 *edge,u8 flags){
 u16 dest=out-arena[reference].tiles;
 u16 source=(u16)edge-(u16)((flags&1)?arena[reference].tiles:JoustUzeboxTileBankBg);
 struct Trace *t=&trace[reference][ncalls[reference]++];
 t->kind=1;t->a=dest/32;t->b=source/32;t->c=source%32;t->d=flags;
 if(dest>=1024 || (dest&31) || arena[reference].v[(u16)row*20+cursor]!=dest/32){shake_error=4;return;}
 RealShiftTile(out,edge,flags);cursor+=step;
 clobber();
}
#define MARK(n) do{__asm__ volatile("":::"memory");shake_marker=(n);__asm__ volatile("":::"memory");}while(0)
static u8 run(u8 left,u8 right,u8 y,s8 shift,u8 pattern){
 memset(arena,0xa6,sizeof arena);memset(trace,0,sizeof trace);memset(ncalls,0,sizeof ncalls);
 for(u16 i=0;i<460;i++){
  u8 rom=pattern==0 || (pattern==2 && (i&1)) || (pattern==3 && (i&2));
  arena[0].v[i]=rom?128+(i*13+pattern*23)%128:i%12;
 }
 for(u16 i=0;i<1024;i++)arena[0].tiles[i]=i*37+(i/4)*3+pattern*19;
 memcpy(arena+1,arena,sizeof arena[0]);
 row=y;step=shift>0?-1:1;cursor=shift>0?right:left;reference=0;free_tile_index=12;
 MARK(1);JoustShiftBackground((void *)0xbeef,left,right,y,shift);MARK(2);
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero){shake_error=1;return 0;}
 u8 after=free_tile_index;free_tile_index=12;reference=1;cursor=shift>0?right:left;
 MARK(3);RefShiftBackground((void *)0xbeef,left,right,y,shift);MARK(4);
 shake_case++;
 if(after!=free_tile_index || ncalls[0]!=ncalls[1] || memcmp(trace[0],trace[1],sizeof trace[0]) || memcmp(arena,arena+1,sizeof arena[0])){shake_error=2;return 0;}
 for(u8 n=0;n<8;n++)if(arena[0].before[n]!=0xa6 || arena[0].middle[n]!=0xa6 || arena[0].after[n]!=0xa6){shake_error=5;return 0;}
 return !shake_error;
}
int main(void){
 static const u8 rows[]={0,1,11,22};
 for(u8 y=0;y<4;y++)for(u8 p=0;p<4;p++)for(u8 left=0;left<20;left++)for(u8 right=left;right<20;right++){
  if(!run(left,right,rows[y],-1,p) || !run(left,right,rows[y],1,p))goto fail;
 }
 for(u16 s=0;s<256;s++)for(u8 x=0;x<3;x++){
  u8 col=x==0?0:x==1?9:19;if(!run(col,col,s%23,(s8)s,s%4))goto fail;
 }
 for(u8 left=1;left<20;left++)for(u8 y=0;y<4;y++)if(!run(left,left-1,rows[y],y&1?1:-1,y))goto fail;
 shake_result=0xa5;for(;;){}
fail:shake_result=0x5a;for(;;){}
}
