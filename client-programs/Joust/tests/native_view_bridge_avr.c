#include <string.h>
#include "joust7800_view.h"
#include "joust7800_ram.h"
#include "joust7800_flash.h"
volatile u8 bridge_result,bridge_error,bridge_marker;
volatile u32 bridge_case;
static u8 reference,calls[2],mutate,seed;
static struct Record {void *context;u8 x,y,tile;} trace[2][8];
/* Unique values expose wrong table indices even where real art repeats. */
static const u8 patterns[28] JOUST_FLASH={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27};
extern void RefBridge(void (*)(void *,u8,u8,u8),void *,const u8 *);
extern void JoustView_BridgePatches(void (*)(void *,u8,u8,u8),void *,const u8 *);
static void sink(void *ctx,u8 x,u8 y,u8 tile){
 u8 i=calls[reference]++;if(i>=8){bridge_error=1;return;}
 trace[reference][i]=(struct Record){ctx,x,y,tile};
 if(mutate){W8(BridgeLeftGfxByte2,R8(BridgeLeftGfxByte2)+seed);W8(BridgeRightGfxByte2,R8(BridgeRightGfxByte2)+seed+i+1);}
 __asm__ volatile("ldi r18,165\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
static u8 run(u8 left,u8 right){
 seed=left^right;void *ctx=seed&1?(void *)0xbeef:0;
 memset(trace,0,sizeof trace);calls[0]=calls[1]=0;
 reference=0;W8(BridgeLeftGfxByte2,left);W8(BridgeRightGfxByte2,right);
 bridge_marker=1;JoustView_BridgePatches(sink,ctx,patterns);bridge_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero)bridge_error=2;
 u8 after_left=R8(BridgeLeftGfxByte2),after_right=R8(BridgeRightGfxByte2);
 reference=1;W8(BridgeLeftGfxByte2,left);W8(BridgeRightGfxByte2,right);
 bridge_marker=3;RefBridge(sink,ctx,patterns);bridge_marker=4;
 if(calls[0]!=8 || calls[1]!=8 || memcmp(trace[0],trace[1],sizeof trace[0]))bridge_error=3;
 if(after_left!=R8(BridgeLeftGfxByte2) || after_right!=R8(BridgeRightGfxByte2))bridge_error=4;
 bridge_case++;return !bridge_error;
}
int main(void){
 for(mutate=0;mutate<2;mutate++)for(u16 left=0;left<256;left++)for(u16 right=0;right<256;right++)if(!run(left,right))goto bad;
 bridge_result=0xa5;for(;;){}
bad:bridge_result=0x5a;for(;;){}
}
