#include <string.h>
#include "joust7800_view.h"
#include "joust7800_ram.h"
#include "joust7800_flash.h"
#include "joust_rom_platforms.h"
volatile u8 background_result,background_error,background_marker;
volatile u32 background_case;
static u8 reference,calls[2],mutate,seed;
static u8 saved[JOUST7800_RAM_SIZE];
static struct Record {void *context;u8 x,y,tile;} trace[2][36];
static const u16 sources[4] JOUST_FLASH={0x1f60,0x1c8a,0x1c34,0x1a71};
static const u8 *const tables[3] JOUST_FLASH={JoustRomBridgePatterns,JoustRomSpawnPositions,JoustRomSpawnCells};
extern void RefBackground(void (*)(void *,u8,u8,u8),void *);
extern void JoustView_BackgroundPatches(void (*)(void *,u8,u8,u8),void *,const u8 *const *);
static void sink(void *ctx,u8 x,u8 y,u8 tile){
 u8 i=calls[reference]++;if(i>=36){background_error=1;return;}
 trace[reference][i]=(struct Record){ctx,x,y,tile};
 if(mutate){
  W8(PlatformPresentBitmask,R8(PlatformPresentBitmask)^seed);
  W8(0x1c35,R8(0x1c35)+seed+i+1);
  W8(LeftLavaLevelWave3,R8(LeftLavaLevelWave3)^1);
  W8(BridgeRightGfxByte2,R8(BridgeRightGfxByte2)+seed+i+1);
 }
 __asm__ volatile("ldi r18,165\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
static void init(u8 a,u8 b,u8 mode){
 W8(BridgeLeftGfxByte2,a);W8(BridgeRightGfxByte2,b);W8(PlatformPresentBitmask,mode?255:a^b);
 for(u8 pad=0;pad<4;pad++){
  u16 addr=JOUST_READ_WORD(sources,pad);
  W8(addr,mode==1?0xb6:mode==2?0x55:b+pad*17);
  W8(addr+1,mode==3?0x9c:mode?0x7c:a+pad*31);
 }
 W8(LeftLavaLevelWave2,mode?0xa8+(a&7):a);W8(LeftLavaLevelWave2+1,b);
 W8(LeftLavaLevelWave3,mode?0xa8+((a+3)&7):a+128);W8(LeftLavaLevelWave3+1,255-b);
}
static u8 run(u8 a,u8 b,u8 mode){
 seed=a^b;void *ctx=seed&1?(void *)0xbeef:0;u8 check_ram=!(a&15) && b==0;
 memset(trace,0,sizeof trace);calls[0]=calls[1]=0;
 reference=0;init(a,b,mode);background_marker=1;JoustView_BackgroundPatches(sink,ctx,tables);background_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero)background_error=2;
 if(check_ram)memcpy(saved,ram,sizeof saved);
 reference=1;init(a,b,mode);background_marker=3;RefBackground(sink,ctx);background_marker=4;
 if(calls[0]!=calls[1] || memcmp(trace[0],trace[1],sizeof trace[0]))background_error=3;
 if(check_ram && memcmp(saved,ram,sizeof saved))background_error=4;
 background_case++;return !background_error;
}
int main(void){
 memset(ram,0xa5,JOUST7800_RAM_SIZE);
 for(u16 a=0;a<256;a++)for(u16 b=0;b<256;b++)if(!run(a,b,0))goto bad;
 for(mutate=0;mutate<2;mutate++)for(u8 mode=0;mode<4;mode++)for(u16 a=0;a<256;a++)if(!run(a,a*73,mode))goto bad;
 background_result=0xa5;for(;;){}
bad:background_result=0x5a;for(;;){}
}
