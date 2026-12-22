/* Full disposable-motion load versus logical packed RAM access. */
#include <string.h>
#include "joust7800_ram.h"
#include "joust_prediction.h"
struct {u8 before[4],bytes[JOUST7800_RAM_SIZE],after[4];} world __attribute__((section(".bss.fixture_world")));
__asm__(".global ram\n.set ram,world+4");
volatile u8 load_result,load_error,load_difference;
volatile u16 load_cases;
static u8 expected_ram[JOUST7800_RAM_SIZE];
struct {u8 before;JoustPreviewMotion value;u8 after;} actual;
static JoustPreviewMotion expected;
#define JoustPreview_Load ReferenceLoad
#include "../docs/reference/prediction_load.c.txt"
#undef JoustPreview_Load
int main(void){
 for(u8 family=0;family<4;family++)for(u16 pattern=0;pattern<256;pattern++)for(u8 slot=0;slot<10;slot++){
  for(u16 i=0;i<sizeof expected_ram;i++)ram[i]=expected_ram[i]=family==0?pattern:family==1?(u8)(i+pattern):family==2?(u8)(i*37+pattern):(u8)((i&1)?pattern:~pattern);
  memset(world.before,0xa5,4);memset(world.after,0x5a,4);actual.before=0x69;actual.after=0x96;
  memset(&actual.value,0x3c,sizeof actual.value);ReferenceLoad(&expected,slot);JoustPreview_Load(&actual.value,slot);
  for(u8 i=0;i<sizeof expected;i++)if(((u8*)&actual.value)[i]!=((u8*)&expected)[i]){load_error=1;load_difference=i;goto bad;}
  if(memcmp(ram,expected_ram,sizeof expected_ram)){load_error=2;goto bad;}
  for(u8 i=0;i<4;i++)if(world.before[i]!=0xa5 || world.after[i]!=0x5a){load_error=3;goto bad;}
  if(actual.before!=0x69 || actual.after!=0x96){load_error=4;goto bad;}
  u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero){load_error=5;goto bad;}
  load_cases++;
 }
 load_result=0xa5;for(;;){}
bad:load_result=0x5a;for(;;){}
}
