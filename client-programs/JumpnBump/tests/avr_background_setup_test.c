#include <stdint.h>
#include <string.h>
uint8_t rcproam_vm[14],rcproam_vm_ram_tiles[2304];
volatile uint16_t setup_parameters[7];
volatile uint8_t setup_return,core_result;
volatile uint8_t setup_known;
volatile uint32_t core_cases,core_clocks[54];
extern uint8_t CheckSetupAbi(void);
static uint8_t map[33],saved_map[33],saved_vm[14],actual[8],expected[8];
static uint32_t rng=0x418fea1d;
static uint32_t next(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
void JnbFetchBackgroundSpan(uint16_t address,uint8_t bank,uint8_t rows,uint8_t *dst,uint8_t cols){
 actual[0]=address;actual[1]=address>>8;actual[2]=bank;actual[3]=rows;
 uint16_t pointer=(uint16_t)dst;actual[4]=pointer;actual[5]=pointer>>8;
 actual[6]=cols;actual[7]++;
}
static uint8_t reference(void){
 uint16_t width;uint32_t base;memcpy(&width,rcproam_vm+4,2);memcpy(&base,rcproam_vm,4);
 uint8_t first=setup_parameters[2],run=setup_parameters[3],py=setup_parameters[5];
 if(width!=44)return 0;
 uint8_t ri=map[1+first];if(ri==255)return 0;
 for(uint8_t j=0;j<run;j++)if(map[1+first+j]!=(uint8_t)(ri+j))return 0;
 uint16_t xterm=(uint16_t)((uint16_t)(setup_parameters[1]+first)*2u);
 uint32_t a=base+((uint32_t)setup_parameters[0]*8u+py)*88u+xterm;
 uint16_t dst=(uint16_t)rcproam_vm_ram_tiles+(uint16_t)ri*64u+(uint16_t)py*8u;
 expected[0]=a;expected[1]=a>>8;expected[2]=a>>16;
 expected[3]=setup_parameters[6];expected[4]=dst;expected[5]=dst>>8;
 expected[6]=run;expected[7]=1;return 1;
}
int main(void){
 for(uint32_t n=0;n<151072UL;n++){
  uint16_t y=n<65536UL?n:next(),x=(n>=65536UL && n<131072UL)?n-65536UL:next();
  uint8_t first=next()%31u,run=1+next()%(31-first),py=next()%8u,rows=1+next()%(8-py);
  uint8_t ri=next()%(37-run);
  for(uint8_t k=0;k<33;k++)map[k]=next();
  for(uint8_t j=0;j<run;j++)map[1+first+j]=ri+j;
  if(n>=131072UL && n%5==0)map[1+first]=255;
  else if(n>=131072UL && n%5==1)map[1+first+next()%run]^=1;
  for(uint8_t k=0;k<14;k++)rcproam_vm[k]=next();
  uint32_t base=next();if(n%3==0)base|=65535UL;
  uint16_t width=n<131072UL?44:(n%7==0?(uint16_t)next():(n%6==0?300:44));
  memcpy(rcproam_vm,&base,4);memcpy(rcproam_vm+4,&width,2);
  memcpy(saved_vm,rcproam_vm,14);memcpy(saved_map,map,33);
  setup_parameters[0]=y;setup_parameters[1]=x;setup_parameters[2]=first;
  setup_parameters[3]=run;setup_parameters[4]=(uint16_t)(map+1);
  setup_parameters[5]=py;setup_parameters[6]=rows;
  memset(actual,0,8);memset(expected,0,8);uint8_t ok=reference();
  setup_known=0;
  if(!CheckSetupAbi() || setup_return!=ok || memcmp(actual,expected,8) ||
     memcmp(map,saved_map,33) || memcmp(rcproam_vm,saved_vm,14)){
   core_result=1;for(;;);
  }
  core_cases++;
  if(ok){
   memset(actual,0,8);setup_known=1;
   if(!CheckSetupAbi() || setup_return!=1 || memcmp(actual,expected,8) ||
      memcmp(map,saved_map,33) || memcmp(rcproam_vm,saved_vm,14)){
    core_result=2;for(;;);
   }
   core_cases++;core_clocks[0]++;
  }
 }
 core_result=165;for(;;);
}
