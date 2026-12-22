#include <stdint.h>
#include <string.h>
extern uint8_t JoustCountBackgroundCells(const uint8_t *,uint8_t);
volatile uint8_t count_result,count_error,count_marker;
volatile uint16_t count_case;
static struct {uint8_t before[8],bytes[255],after[8];} memory;
static uint8_t original[sizeof memory];
static __attribute__((noinline)) uint8_t reference(const uint8_t *p,uint8_t length){
 volatile uint8_t count=0;
 for(uint8_t n=0;n<length;n++)for(uint8_t bit=0;bit<8;bit++)if(p[n]&(1u<<bit))count++;
 return count;
}
int main(void){
 if(JoustCountBackgroundCells(0,0)!=0){count_error=1;goto fail;}
 for(count_case=0;count_case<16128;count_case++){
  memset(&memory,0xa6,sizeof memory);uint8_t length=58;memset(memory.bytes,0,255);
  if(count_case<14848)memory.bytes[count_case>>8]=count_case;
  else if(count_case<15104)memset(memory.bytes,(uint8_t)count_case,58);
  else{
   uint16_t c=count_case-15104;length=c;uint8_t pattern=c>>8;
   for(uint16_t n=0;n<length;n++)memory.bytes[n]=pattern==0?0:pattern==1?255:pattern==2?(n&1?0xaa:0x55):(uint8_t)(n*37+length);
  }
  memcpy(original,&memory,sizeof memory);
  count_marker=1;uint8_t got=JoustCountBackgroundCells(memory.bytes,length);count_marker=2;
  uint8_t zero;__asm__ volatile("mov %0,r1":"=r"(zero));
  if(zero){count_error=2;goto fail;}
  count_marker=3;uint8_t want=reference(memory.bytes,length);count_marker=4;
  if(got!=want){count_error=3;goto fail;}
  if(memcmp(original,&memory,sizeof memory)){count_error=4;goto fail;}
 }
 count_result=0xa5;for(;;){}
fail:count_result=0x5a;for(;;){}
}
