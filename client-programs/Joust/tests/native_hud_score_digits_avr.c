#include <stdint.h>
#include <string.h>
#include "joust_asm_offsets.h"
typedef uint8_t u8;
typedef char native_game_ram_size[(JO_RAM_BYTES==1037)?1:-1];
u8 storage[JO_RAM_BYTES+2] __attribute__((nocommon));
__asm__(".global ram\n.set ram,storage+1\n");
extern u8 ram[JO_RAM_BYTES];
static u8 expected[JO_RAM_BYTES],trace[14][10],saved_trace[14][10],count,script,selection;
volatile u8 digits_result,digits_error,digits_marker,digits_zero;
volatile uint32_t digits_case;
extern void ReferenceScoreDisplay(void),UpdateScoreDisplay(void);
void __attribute__((noinline)) JoustHudChar(u8 value){
 if(count>=14){digits_error=1;return;}
 u8 *p=trace[count];p[0]=value;p[1]=ram[JO_Temp5E];p[2]=ram[JO_PlayerCount];
 for(u8 i=0;i<6;i++)p[3+i]=ram[JO_P0Score+i];p[9]=ram[23];
 ram[JO_Temp5E]++;
 if(script&1)for(u8 i=0;i<6;i++)ram[JO_P0Score+i]^=count*37+i*61+17;
 if((script&2) && count==6)ram[JO_PlayerCount]=selection?0:129;
 if(script&4){ram[JO_Temp5E]^=count*13+99;ram[23]+=value+count;}
 count++;
 __asm__ volatile("ldi r18,171\nldi r19,192\nldi r20,221\nldi r21,98\nldi r22,37\nldi r23,184\nldi r24,19\nldi r25,255\nldi r26,143\nldi r27,72\nldi r30,187\nldi r31,6":::"r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31");
}
static void setup(void){
 uint16_t c=digits_case;
 memset(storage,0xa5,sizeof storage);memset(trace,0,sizeof trace);count=0;script=0;selection=(c>>3)&1;
 ram[JO_Temp5E]=c*13;memset(ram+JO_P0Score,0,6);ram[JO_PlayerCount]=0;
#if DIGITS_BATCH==0
 script=(c>>5)&7;ram[JO_PlayerCount]=c;
 for(u8 seat=0;seat<2;seat++){
  u8 lead=(c>>(seat*3))&7;
  for(u8 d=0;d<6;d++){
   u8 v=d<lead?0:d==lead?1+(c%15):(c*137+d*73+seat*31)&15;
   ram[JO_P0Score+seat*3+d/2]|=v<<(d&1?0:4);
  }
 }
#elif DIGITS_BATCH<=6
 u8 mode=DIGITS_BATCH-1,seat=mode/3,pair=mode%3;
 const u8 first[3]={0,1,0},second[3]={1,2,2};
 ram[JO_P0Score+seat*3+first[pair]]=c;
 ram[JO_P0Score+seat*3+second[pair]]=c>>8;
 ram[JO_PlayerCount]=seat;
#else
 ram[JO_PlayerCount]=c;
 for(u8 i=0;i<6;i++)ram[JO_P0Score+i]=(c>>8)*137+i*73;
#endif
}
#define MARK(n) do{__asm__ volatile("":::"memory");digits_marker=n;__asm__ volatile("":::"memory");}while(0)
int main(void){
 for(digits_case=DIGITS_FIRST;digits_case<DIGITS_FIRST+DIGITS_COUNT;digits_case++){
  setup();MARK(1);UpdateScoreDisplay();MARK(2);
  __asm__ volatile("mov %0,r1":"=r"(digits_zero));
  if(storage[0]!=0xa5 || storage[sizeof storage-1]!=0xa5){digits_error=3;goto bad;}
  memcpy(expected,ram,sizeof expected);memcpy(saved_trace,trace,sizeof trace);u8 saved_count=count;
  setup();MARK(3);ReferenceScoreDisplay();MARK(4);
  if(digits_zero || memcmp(expected,ram,sizeof expected) || memcmp(saved_trace,trace,sizeof trace) || count!=saved_count || storage[0]!=0xa5 || storage[sizeof storage-1]!=0xa5){digits_error=2;goto bad;}
 }
 digits_result=0xa5;for(;;){}
bad:digits_result=0x5a;for(;;){}
}
