
#include <stdint.h>
#include <string.h>
uint8_t s240_lut[3328],s240_hud_map[31],stage[93];
asm(".global s240_workspace,s240_pair_lut,s240_cache\n.set s240_workspace,s240_lut+1281\n.set s240_pair_lut,s240_lut+1024\n.set s240_cache,s240_lut+1376");
uint16_t position,calls,fault;
volatile uint16_t failure,cases;
volatile uint8_t passed;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{++cases;if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
uint8_t byte(uint16_t at){return at<4?"GPS2"[at]:(uint8_t)(at*17+(at>>8));}
uint8_t fail(void){return ++calls==fault;}
uint8_t pf_mount(void *p){CHECK(p==s240_lut+1281);return fail();}
uint8_t BootFsOpen(uint8_t asset){CHECK(asset==4);position=0;uint32_t size=3840;memcpy(s240_lut+1281+23,&size,4);return fail();}
uint8_t pf_lseek(uint32_t at){CHECK(at==512);position=at;return fail();}
uint8_t ReadExact(void *p,uint16_t n){if(fail())return 0;CHECK(position+n<=3840);uint8_t *q=p;while(n--){if(q)*q++=byte(position);++position;}return 1;}
void SpiWriteSmall1(uint16_t at,void *p,uint8_t n){CHECK(n==31 && at>=(uint16_t)129306 && at<=(uint16_t)129368);memcpy(stage+at-(uint16_t)129306,p,n);}
void SpiReadSmall1(uint16_t at,void *p,uint8_t n){CHECK(at==(uint16_t)129306 && n==93 && p==s240_lut+1281);memcpy(p,stage,n);}
extern uint8_t PauseLoad(void);
int main(void){
 CHECK(!PauseLoad());uint16_t operations=calls;
 for(uint16_t i=0;i<1281;i++)CHECK(s240_lut[i]==byte(512+i));
 for(uint8_t y=0;y<8;y++){
  for(uint8_t x=0;x<93;x++)CHECK(s240_lut[1281+y*256+x]==byte(1793+y*256+x));
  for(uint8_t x=0;x<160;x++)CHECK(s240_lut[1376+y*256+x]==byte(1888+y*256+x));
 }
 for(fault=1;fault<=operations;fault++){calls=0;CHECK(PauseLoad()!=0);}
 passed=1;test_done();for(;;);
}
