/* Independently check every visible cell in every compact delta slot. */
#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
u16 joust_native_admitted_birds;
struct {u8 before;u8 count,low[12];u16 high;u8 after;} delta;
struct {u8 before,bits[58],after;} bitmap;
u16 JoustMarkCellsAndBlits(const void *,u8,u8 *);
volatile u8 delta_result,delta_error;
volatile u16 delta_cases;
static u8 check(u16 cell,u8 slot){
 memset(&delta,0xa6,sizeof delta);memset(&bitmap,0,sizeof bitmap);
 bitmap.before=bitmap.after=0x69;delta.count=slot;
 u16 previous=delta.high;u8 command[4]={(cell%20)*8,(cell/20)*8,0,4};
 joust_native_admitted_birds=(u16)&delta.count;
 u16 result=JoustMarkCellsAndBlits(command,1,bitmap.bits);
 if(result!=0x101 || delta.count!=slot+1 || delta.low[slot]!=(u8)cell ||
    delta.high!=((previous>>1)|((cell>>8)<<15))){delta_error=1;return 0;}
 for(u8 i=0;i<58;i++)if(bitmap.bits[i]!=(i==(cell>>3)?1u<<(cell&7):0)){delta_error=2;return 0;}
 for(u8 i=0;i<12;i++)if(i!=slot && delta.low[i]!=0xa6){delta_error=3;return 0;}
 u16 high=delta.high;
 if(JoustMarkCellsAndBlits(command,1,bitmap.bits)!=0x100 || delta.count!=slot+1 || delta.high!=high){delta_error=4;return 0;}
 /* A thirteenth new bit is refused without losing the first twelve records. */
 delta.count=12;memset(bitmap.bits,0,58);
 if(JoustMarkCellsAndBlits(command,1,bitmap.bits)!=0x100 || delta.count!=255 || delta.high!=high){delta_error=5;return 0;}
 for(u8 i=0;i<58;i++)if(bitmap.bits[i]){delta_error=6;return 0;}
 if(delta.before!=0xa6 || delta.after!=0xa6 || bitmap.before!=0x69 || bitmap.after!=0x69){delta_error=7;return 0;}
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero){delta_error=8;return 0;}
 return 1;
}
int main(void){
 for(u16 cell=0;cell<460;cell++)for(u8 slot=0;slot<12;slot++){
  if(!check(cell,slot)){delta_result=0x5a;for(;;){}}
  delta_cases++;
 }
 delta_result=0xa5;for(;;){}
}
