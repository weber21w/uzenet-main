#include <stdint.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "joust7800_view.h"
#include "joust_uzebox_assets.h"
#include "joust_prediction.h"
#define JOUST_UZEBOX_ASSET_PROGMEM PROGMEM
#include "append_cells_assets.inc"
#include "append_cells_cases.inc"
struct SpriteStruct {u8 x,y,tileIndex,flags;};
struct Arena {u8 before[8];struct SpriteStruct commands[38];u8 after[8];};
struct Arena arena[2] __attribute__((section(".bss.append_arena")));
__asm__(".global sprites\n.set sprites,arena+8");
u16 planned_work;
u8 joust_frontend_mode;
volatile u8 append_result,append_error,append_marker;
volatile uint32_t append_case;
static u8 reference,ncalls[2],change_mode;
struct Trace {u8 bank,tile,x,y,flip,mask;u16 work;};
static struct Trace trace[2][16];
extern u8 JoustAppendCells(const JoustViewSprite *,u8,const JoustPreviewPose *),RefAppendCells(const JoustViewSprite *,u8,const JoustPreviewPose *);
extern u8 RealSpriteCoverage(u8,u8,u8,u8,u8);
static inline void clobber(void){
 __asm__ volatile("ldi r18,165\n\tmov r0,r18\n\tldi r19,61\n\tldi r20,237\n\tldi r21,116\n\tldi r22,31\n\tldi r23,186\n\tldi r24,205\n\tldi r25,53\n\tldi r26,218\n\tldi r27,72\n\tldi r30,242\n\tldi r31,24\n\t":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
u8 JoustSpriteCoverage(u8 bank,u8 tile,u8 x,u8 y,u8 flip){
 u8 mask=RealSpriteCoverage(bank,tile,x,y,flip),n=ncalls[reference]++;
 if(n>=16){append_error=4;return 0;}
 struct Trace *t=&trace[reference][n];
 t->bank=bank;t->tile=tile;t->x=x;t->y=y;t->flip=flip;t->mask=mask;t->work=planned_work;
 if(change_mode)joust_frontend_mode=joust_frontend_mode==3?2:3;
 clobber();return mask;
}
#define MARK(n) do{__asm__ volatile("":::"memory");append_marker=(n);__asm__ volatile("":::"memory");}while(0)
static u8 run(const JoustViewSprite *sprite,u8 count,const JoustPreviewPose *pose,u8 mode){
 memset(arena,0xa6,sizeof arena);memset(trace,0,sizeof trace);memset(ncalls,0,sizeof ncalls);
 u16 before=(u16)append_case*257u;change_mode=(append_case&127)==127;
 reference=0;planned_work=before;joust_frontend_mode=mode;
 MARK(1);u8 got=JoustAppendCells(sprite,count,pose);MARK(2);
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero){append_error=1;return 0;}
 u16 work=planned_work;u8 after_mode=joust_frontend_mode;
 reference=1;planned_work=before;joust_frontend_mode=mode;
 MARK(3);u8 want=RefAppendCells(sprite,count,pose);MARK(4);
 if(got!=want || work!=planned_work || after_mode!=joust_frontend_mode || ncalls[0]!=ncalls[1] || memcmp(trace[0],trace[1],sizeof trace[0]) || memcmp(arena,arena+1,sizeof arena[0])){append_error=2;return 0;}
 for(u8 n=0;n<8;n++)if(arena[0].before[n]!=0xa6 || arena[0].after[n]!=0xa6){append_error=3;return 0;}
 append_case++;return !append_error;
}
int main(void){
 static const u8 coords[][2] PROGMEM={{0,0},{1,1},{7,7},{159,183},{160,184},{247,255},{248,8},{255,15}};
 static const u8 counts[]={0,33,37,38,255};
 JoustViewSprite sprite={0,0,0x12,0x40,0,0,8,8,0};
 /* Every byte coordinate pair. Distribute all four banks across the grid. */
 for(u16 y=0;y<256;y++)for(u16 x=0;x<256;x++){
  u8 a=(x+y)&3;u8 idx=a==0?0:a==1?2:a==2?14:15;
  sprite.sprite_id=pgm_read_byte(&assets[idx].id);sprite.tile_id=pgm_read_byte(&assets[idx].first);
  sprite.x=x;sprite.y=y;sprite.flags=((x>>1)&1)|((y&3)<<6);sprite.type=(x&4)?8:0;
  if(!run(&sprite,0,0,2))goto fail;
 }
 for(u8 a=0;a<20;a++)for(u8 frame=0;frame<pgm_read_byte(&assets[a].count);frame++)for(u8 pos=0;pos<8;pos++)for(u8 flags=0;flags<8;flags++)for(u8 c=0;c<sizeof counts;c++){
  sprite.sprite_id=pgm_read_byte(&assets[a].id);sprite.tile_id=pgm_read_byte(&assets[a].first)+frame;
  sprite.w=pgm_read_byte(&assets[a].w);sprite.h=pgm_read_byte(&assets[a].h);sprite.type=a==16?8:0;
  sprite.x=pgm_read_byte(&coords[pos][0]);sprite.y=pgm_read_byte(&coords[pos][1]);sprite.flags=(flags&1)|((flags>>1)<<6);
  JoustPreviewPose pose={0,(u8)(sprite.x+32),(u8)(sprite.y+16),(u8)(pos%3==0?255:pos%3),sprite.tile_id};
  if(!run(&sprite,counts[c],pos&1?&pose:0,pos&2?3:2))goto fail;
 }
 /* All descriptor IDs, including unsupported IDs; preview near y clamp. */
 sprite.w=8;sprite.h=8;sprite.type=0;sprite.flags=193;
 for(u16 id=0;id<256;id++){
  sprite.sprite_id=id;u32 d=JoustUzebox_SpriteDescriptor(id);sprite.tile_id=d;
  for(u8 y=0;y<18;y++){
   JoustPreviewPose pose={0,31,y,(u8)(y&1?255:0),sprite.tile_id};
   if(!run(&sprite,33,&pose,y&1?3:2))goto fail;
  }
 }
 /* Rounding and empty geometry: source indices wrap as byte arithmetic. */
 static const u8 dims[]={0,1,7,8,9,15,16,17,23,24,25,31,32};
 sprite.sprite_id=0x10;sprite.tile_id=0x20;sprite.x=0;sprite.y=0;
 for(u8 w=0;w<sizeof dims;w++)for(u8 h=0;h<sizeof dims;h++){
  sprite.w=dims[w];sprite.h=dims[h];if(!run(&sprite,37,0,2))goto fail;
 }
 /* Spawn feet always use the special renderer, even with no palette tint. */
 sprite.sprite_id=0x91;sprite.type=9;sprite.w=sprite.h=8;
 for(u16 f=0;f<256;f++)for(u8 align=0;align<64;align++){
  sprite.tile_id=0xc0+f%3;sprite.flags=f;sprite.x=40+(align&7);sprite.y=80+(align>>3);
  if(!run(&sprite,counts[align%sizeof counts],0,2))goto fail;
 }
 append_result=0xa5;for(;;){}
fail:append_result=0x5a;for(;;){}
}
