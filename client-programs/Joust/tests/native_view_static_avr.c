#include <string.h>
#include "joust7800_view.h"
#include "joust7800_ram.h"
#include "joust7800_flash.h"
#include "joust_rom_platforms.h"
volatile u8 static_result,static_error,static_marker;
volatile u32 static_case;
static u8 reference,calls[2],mode,seed,phase,bg_calls[2],message_calls[2];
static JoustViewFrame frame;
static u8 saved[JOUST7800_RAM_SIZE];
static struct Record {void *context;u8 phase,x,y,tile;} trace[2][112];
static const u8 *const tables[3] JOUST_FLASH={&JoustRomPlatforms[0][0],JoustRomPlatformCells,JoustRomBottomCells};
extern void RefStatic(JoustViewFrame *),JoustView_StaticTiles(JoustViewFrame *,const u8 *const *);
static void sink(void *ctx,u8 x,u8 y,u8 tile){
 u8 i=calls[reference]++;if(i>=112){static_error=1;return;}
 trace[reference][i]=(struct Record){ctx,phase,x,y,tile};
 if(mode&1){
  W8(PlatformPresentBitmask,R8(PlatformPresentBitmask)^seed);
  W8(ESRoutineIndex+14,seed+i);W8(ESRoutineIndex+15,seed+i*3);W8(ESRoutineIndex+16,seed+i*7);
 }
 if(mode&2)frame.sink_context=(void *)(i&1?0xbeef:0xca7e);
 if((mode&4) && i==seed%96)frame.tile_sink=0;
 __asm__ volatile("ldi r18,165\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
/* Exercise the final callback adapter, including row 23 and clipped edges. */
void JoustView_VisitBackgroundPatches(void (*out)(void *,u8,u8,u8),void *ctx){
 if(ctx!=&frame || phase!=0)static_error=5;
 bg_calls[reference]++;phase=1;
 out(ctx,0,0,seed);out(ctx,19,23,seed+1);out(ctx,20,0,seed+2);out(ctx,0,24,seed+3);
 out(ctx,255,255,seed+4);out(ctx,19,22,seed+5);out(ctx,4,7,seed+6);out(ctx,7,16,seed+7);
}
void JoustView_MessageGlyphs(JoustViewFrame *f){
 if(f!=&frame || phase!=1)static_error=6;
 message_calls[reference]++;phase=2;
 if(f->tile_sink)f->tile_sink(f->sink_context,2,4,0xa1);
}
static void init(u8 present,u8 state){
 memset(&frame,0x5a,sizeof frame);frame.tile_sink=mode&8?0:sink;frame.sink_context=seed&1?0:(void *)0xbeef;
 W8(PlatformPresentBitmask,present);W8(ESRoutineIndex+14,state);W8(ESRoutineIndex+15,state+17);W8(ESRoutineIndex+16,state+31);phase=0;
}
static u8 run(u8 present,u8 state){
 seed=state^present;calls[0]=calls[1]=bg_calls[0]=bg_calls[1]=message_calls[0]=message_calls[1]=0;
 u8 check_ram=present==0 && !(state&15);
 reference=0;init(present,state);static_marker=1;JoustView_StaticTiles(&frame,tables);static_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero)static_error=2;
 JoustViewFrame after=frame;if(check_ram)memcpy(saved,ram,sizeof saved);
 reference=1;init(present,state);static_marker=3;RefStatic(&frame);static_marker=4;
 if(calls[0]!=calls[1] || memcmp(trace[0],trace[1],calls[0]*sizeof trace[0][0]) || memcmp(&after,&frame,sizeof frame))static_error=3;
 if(check_ram && memcmp(saved,ram,sizeof saved))static_error=4;
 if(bg_calls[0]!=1 || bg_calls[1]!=1 || message_calls[0]!=1 || message_calls[1]!=1)static_error=7;
 static_case++;return !static_error;
}
int main(void){
 memset(ram,0xa5,JOUST7800_RAM_SIZE);
 for(u16 state=STATE_BEGIN;state<STATE_END;state++)for(u16 present=0;present<256;present++)if(!run(present,state))goto bad;
#if MUTATION_CASES
 for(mode=0;mode<16;mode++)for(u16 present=0;present<256;present++)if(!run(present,present*73))goto bad;
#endif
 static_result=0xa5;for(;;){}
bad:static_result=0x5a;for(;;){}
}
