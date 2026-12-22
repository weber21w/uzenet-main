#include <stdint.h>
#include <string.h>
#include "joust_asm_offsets.h"
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
typedef char native_map[(JO_RAM_BYTES==1037)?1:-1];
struct {u8 before,data[JO_RAM_BYTES],after;} game __attribute__((nocommon));
static u8 expected[sizeof game],busy,delay,ready,pending;
static u32 gets,clears;
static u16 digest;
volatile u8 wait_result,wait_error,wait_marker,wait_zero;
volatile u32 wait_case;
extern void WaitVsync(int),RefWait(int);
#define CLOBBER() __asm__ volatile("ldi r18,171\nldi r19,192\nldi r20,221\nldi r21,98\nldi r22,37\nldi r23,184\nldi r24,19\nldi r25,255\nldi r26,143\nldi r27,72\nldi r30,187\nldi r31,6":::"r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory")
u8 GetVsyncFlag(void){
 gets++;u8 value=busy?0:ready;if(busy)busy--;else pending=1;
 digest=(digest<<1)|(digest>>15);digest^=value+1;
 game.data[(u16)gets&1023]^=value+3;
 CLOBBER();return value;
}
void ClearVsyncFlag(void){
 if(!pending)wait_error=1;pending=0;clears++;busy=delay;
 digest=(digest<<1)|(digest>>15);digest^=0x107;
 game.data[256+((u16)clears&255)]^=0x53;
 CLOBBER();
}
static int setup(void){
 u16 c=wait_case;int count;
 gets=clears=0;digest=0x9876;pending=0;
 for(u16 i=0;i<sizeof game;i++)((u8*)&game)[i]=c+i*37;
#if WAIT_BATCH==0
 count=c&63;delay=(c>>4)&3;ready=1+(c>>5)%255;
#elif WAIT_BATCH==1
 count=(int)(0x8000u+c);delay=3;ready=255;
#elif WAIT_BATCH==2
 count=c&255;delay=c&3;ready=c>>8;if(!ready)ready=128;
#elif WAIT_BATCH==3
 static const u16 counts[]={256,257,511,512,513,1023,1024,32766,32767};
 static const u8 flags[]={1,127,128,255};
 count=counts[c/16];delay=(c/4)&3;ready=flags[c&3];
#else
 count=0;delay=3;ready=128;
#endif
 busy=delay;return count;
}
#define MARK(n) do{__asm__ volatile("":::"memory");wait_marker=n;__asm__ volatile("":::"memory");}while(0)
int main(void){
 for(wait_case=WAIT_FIRST;wait_case<WAIT_FIRST+WAIT_COUNT;wait_case++){
  int count=setup();MARK(1);WaitVsync(count);MARK(2);
  __asm__ volatile("mov %0,r1":"=r"(wait_zero));
  u32 saved_gets=gets,saved_clears=clears;u16 saved_digest=digest;u8 saved_busy=busy,saved_pending=pending;
  u32 expected_clears=count>0?(u16)count:0;
  if(wait_zero || wait_error || clears!=expected_clears || gets!=expected_clears*(delay+1u)){wait_error=2;goto bad;}
  memcpy(expected,&game,sizeof game);
  setup();MARK(3);RefWait(count);MARK(4);
  if(wait_error || saved_gets!=gets || saved_clears!=clears || saved_digest!=digest || saved_busy!=busy || saved_pending!=pending || memcmp(expected,&game,sizeof game)){wait_error=3;goto bad;}
 }
 wait_result=0xa5;for(;;){}
bad:wait_result=0x5a;for(;;){}
}
