#include <stdint.h>
#include <string.h>
static struct {uint8_t before[8],bitmap[60],after[8];} memory __attribute__((section(".bss.shake_memory")));
__asm__(".global joust_native_tile_scratch\n.set joust_native_tile_scratch,memory+8");
extern void JoustMarkShakeSpan(void *,uint8_t,uint8_t,uint8_t,int8_t);
volatile uint8_t shake_result,shake_error,shake_marker;
#define MARK(n) do { __asm__ volatile("":::"memory");shake_marker=(n);__asm__ volatile("":::"memory"); } while(0)
volatile uint16_t shake_case;
static uint8_t initial[sizeof memory],expected[sizeof memory];
__attribute__((noinline)) void reference(void *context,uint8_t left,uint8_t right,uint8_t row,int8_t shift){
 (void)context;(void)shift;
 for(uint8_t x=left;x<=right;x++){uint16_t cell=(uint16_t)row*20+x;memory.bitmap[cell>>3]|=1u<<(cell&7);}
}
int main(void){
 for(shake_case=0;shake_case<38400;shake_case++){
  uint16_t n=shake_case%9600;uint8_t row=n/400,left=(n%400)/20,right=n%20,pattern=shake_case/9600;
  memset(&memory,0xa6,sizeof memory);
  for(uint8_t i=0;i<60;i++)memory.bitmap[i]=pattern==0?0:pattern==1?255:pattern==2?0x55:(uint8_t)(i*37+shake_case);
  memcpy(initial,&memory,sizeof memory);int8_t shift=(shake_case%3)-1;
  MARK(1);JoustMarkShakeSpan((void *)(uintptr_t)shake_case,left,right,row,shift);MARK(2);
  uint8_t zero;__asm__ volatile("mov %0,r1":"=r"(zero));
  if(zero){shake_error=1;goto fail;}
  memcpy(expected,&memory,sizeof memory);memcpy(&memory,initial,sizeof memory);
  MARK(3);reference((void *)(uintptr_t)shake_case,left,right,row,shift);MARK(4);
  if(memcmp(expected,&memory,sizeof memory)){shake_error=2;goto fail;}
  if(memcmp(expected,initial,8)||memcmp(expected+68,initial+68,8)){shake_error=3;goto fail;}
 }
 shake_result=0xa5;for(;;){}
fail:shake_result=0x5a;for(;;){}
}
