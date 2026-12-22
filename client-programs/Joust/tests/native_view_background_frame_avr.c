#include <string.h>
#include "joust7800_view.h"
#include "joust7800_ram.h"
#include "joust7800_flash.h"
#include "joust_rom_platforms.h"
volatile u8 background_frame_result,background_frame_error,background_frame_marker,background_guard_error;
volatile u32 background_frame_case;
static u8 reference,calls[2],mode,seed;
static struct Record {void *context;u8 x,y,tile;} trace[2][200];
const u8 *const JoustView_StaticTables[3] JOUST_FLASH={&JoustRomPlatforms[0][0],JoustRomPlatformCells,JoustRomBottomCells};
static const u8 *const patch_tables[3] JOUST_FLASH={JoustRomBridgePatterns,JoustRomSpawnPositions,JoustRomSpawnCells};
static const u16 buffers[4] JOUST_FLASH={MessageLine0Buffer,MessageLine1Buffer,MessageLine2Buffer,MessageLine3Buffer};
static const u16 pads[4] JOUST_FLASH={0x1f60,0x1c8a,0x1c34,0x1a71};
extern void RefBackground(void (*)(void *,u8,u8,u8),void *);
extern void RefBackgroundSpans(void (*)(void *,u8,u8,u8),void (*)(void *,u8,u8,u8,u8),void *);
extern void ActualStatic(JoustViewFrame *,const u8 *const *);
extern void JoustView_BackgroundPatches(void (*)(void *,u8,u8,u8),void *,const u8 *const *);
static void sink(void *ctx,u8 x,u8 y,u8 tile){
 u8 i=calls[reference]++;if(i>=200){background_frame_error=1;return;}
 trace[reference][i]=(struct Record){ctx,x,y,tile};
 if(mode&8){
  W8(PlatformPresentBitmask,R8(PlatformPresentBitmask)^seed);W8(ESRoutineIndex+14,seed+i);
  W8(MessageLine0Timer+3,0);u16 addr=MessageLine3Buffer+((i+1)&15);W8(addr,R8(addr)^seed);
 }
 __asm__ volatile("ldi r18,165\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
static void span(void *ctx,u8 x0,u8 x1,u8 y,u8 tile){(void)ctx;(void)x0;(void)x1;(void)y;(void)tile;background_frame_error=2;}
/* Inspect only the six valid bytes, then run the real shared assembly core. */
void JoustView_StaticTiles(JoustViewFrame *f,const u8 *const *tables){
 u8 prefix[6];memcpy(prefix,f,6);u16 wanted_sink=(u16)(mode&1?0:sink),wanted_ctx=mode&2?0:0xbeef;
 if((u16)(prefix[0]|((u16)prefix[1]<<8))!=wanted_sink || prefix[2] || prefix[3] || (u16)(prefix[4]|((u16)prefix[5]<<8))!=wanted_ctx || tables!=JoustView_StaticTables)background_frame_error=3;
 ActualStatic(f,tables);
}
void JoustView_VisitBackgroundPatches(void (*out)(void *,u8,u8,u8),void *ctx){JoustView_BackgroundPatches(out,ctx,patch_tables);}
static void init(void){
 memset(ram,0xa5,JOUST7800_RAM_SIZE);
 W8(PlatformPresentBitmask,seed);W8(ESRoutineIndex+14,seed);W8(ESRoutineIndex+15,seed+17);W8(ESRoutineIndex+16,seed+31);
 W8(BridgeLeftGfxByte2,seed);W8(BridgeRightGfxByte2,seed*73);
 for(u8 pad=0;pad<4;pad++){u16 addr=JOUST_READ_WORD(pads,pad);W8(addr,seed&1?0xb6:0x55);W8(addr+1,seed&2?0x9c:0x7c);}
 W8(LeftLavaLevelWave2,0xa8+(seed&7));W8(LeftLavaLevelWave2+1,seed);
 W8(LeftLavaLevelWave3,0xa8+((seed+3)&7));W8(LeftLavaLevelWave3+1,255-seed);
 for(u8 line=0;line<4;line++){
  W8(MessageLine0Timer+line,seed&4?255:0);W8(MessageLine0Enable+line,seed);
  u8 *buffer=RP(JOUST_READ_WORD(buffers,line));for(u8 col=0;col<16;col++)buffer[col]=seed+line*17+col*13;
 }
}
static u16 checksum(void){u16 value=0;for(u16 i=0;i<JOUST7800_RAM_SIZE;i++)value=(value<<1 | value>>15)^ram[i];return value;}
static u8 run(u8 entry){
 void (*out)(void *,u8,u8,u8)=mode&1?0:sink;void *ctx=mode&2?0:(void *)0xbeef;
 void (*sp)(void *,u8,u8,u8,u8)=mode&4?0:span;calls[0]=calls[1]=0;
 reference=0;init();background_frame_marker=1;
 if(entry)JoustView_VisitBackgroundSpans(out,sp,ctx);else JoustView_VisitBackground(out,ctx);
 background_frame_marker=2;u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero)background_frame_error=4;
 u16 after=!(seed&31)?checksum():0;
 reference=1;init();background_frame_marker=3;
 if(entry)RefBackgroundSpans(out,sp,ctx);else RefBackground(out,ctx);
 background_frame_marker=4;
 if(calls[0]!=calls[1] || memcmp(trace[0],trace[1],calls[0]*sizeof trace[0][0]))background_frame_error=5;
 if(!(seed&31) && after!=checksum())background_frame_error=6;
 if(background_guard_error)background_frame_error=7;
 background_frame_case++;return !background_frame_error;
}
int main(void){
 for(mode=0;mode<16;mode++)for(u16 value=0;value<256;value++)for(u8 entry=0;entry<2;entry++){seed=value;if(!run(entry))goto bad;}
 background_frame_result=0xa5;for(;;){}
bad:background_frame_result=0x5a;for(;;){}
}
