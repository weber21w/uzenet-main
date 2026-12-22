#include <stdint.h>
#include <string.h>
#include "joust_asm_offsets.h"
typedef uint8_t u8;
typedef char native_game_ram_size[(JO_RAM_BYTES==1037)?1:-1];
u8 storage[JO_RAM_BYTES+2] __attribute__((nocommon));
__asm__(".global ram\n.set ram,storage+1\n");
extern u8 ram[JO_RAM_BYTES];
static u8 expected[JO_RAM_BYTES],trace[8][6],saved_trace[8][6],count,script;
volatile u8 lives_result,lives_error,lives_marker,lives_zero;
volatile uint32_t lives_case;
extern void ReferenceLives(void),UpdatePlayerLivesDisplayed(void);
void __attribute__((noinline)) JoustHudChar(u8 value){
 if(count>=8){lives_error=1;return;}
 u8 *p=trace[count];p[0]=value;p[1]=ram[JO_Temp5E];p[2]=ram[JO_P0Lives];p[3]=ram[JO_P0Lives+1];p[4]=ram[JO_DemoMode];p[5]=ram[23];
 ram[JO_Temp5E]++;
 if(script&1){ram[JO_P0Lives]+=17+count;ram[JO_P0Lives+1]^=129+count;}
 if(script&2)ram[JO_DemoMode]=count*61+17;
 if(script&4){ram[JO_Temp5E]^=count*37+99;ram[23]+=value+count;}
 count++;
 __asm__ volatile("ldi r18,171\nldi r19,192\nldi r20,221\nldi r21,98\nldi r22,37\nldi r23,184\nldi r24,19\nldi r25,255\nldi r26,143\nldi r27,72\nldi r30,187\nldi r31,6":::"r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31");
}
static void setup(void){
 uint16_t c=lives_case;
 memset(storage,0xa5,sizeof storage);memset(trace,0,sizeof trace);count=0;script=0;
 ram[JO_Temp5E]=c*13;
 ram[JO_P0Lives]=c;ram[JO_P0Lives+1]=c>>8;
#if LIVES_BATCH==0
 script=(c>>5)&7;ram[JO_DemoMode]=(c&15)==0?(c>>4)|1:0;
#else
 ram[JO_DemoMode]=LIVES_BATCH==2?(u8)c:0;
 script=LIVES_BATCH==2?(c>>8)&7:0;
#endif
}
#define MARK(n) do{__asm__ volatile("":::"memory");lives_marker=n;__asm__ volatile("":::"memory");}while(0)
int main(void){
 for(lives_case=LIVES_FIRST;lives_case<LIVES_FIRST+LIVES_COUNT;lives_case++){
  setup();MARK(1);UpdatePlayerLivesDisplayed();MARK(2);
  __asm__ volatile("mov %0,r1":"=r"(lives_zero));
  if(storage[0]!=0xa5 || storage[sizeof storage-1]!=0xa5){lives_error=3;goto bad;}
  memcpy(expected,ram,sizeof expected);memcpy(saved_trace,trace,sizeof trace);u8 saved_count=count;
  setup();MARK(3);ReferenceLives();MARK(4);
  if(lives_zero || memcmp(expected,ram,sizeof expected) || memcmp(saved_trace,trace,sizeof trace) || count!=saved_count || storage[0]!=0xa5 || storage[sizeof storage-1]!=0xa5){lives_error=2;goto bad;}
 }
 lives_result=0xa5;for(;;){}
bad:lives_result=0x5a;for(;;){}
}
