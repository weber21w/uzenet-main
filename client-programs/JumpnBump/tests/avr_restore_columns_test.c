#include <stdint.h>
#include <string.h>
volatile uint16_t restore_parameters[7];
volatile uint8_t core_result;
volatile uint32_t core_cases,core_clocks[54];
extern uint8_t CheckRestoreAbi(void);
static uint8_t columns[33],map[33],saved_columns[33],saved_map[33];
static uint8_t actual[248],expected[248],actual_count,expected_count,count;
uint8_t rcproam_vm[14];
static uint8_t saved_vm[14];
static uint32_t rng=0x448fea1d;
static uint32_t next(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void record(uint8_t *out,uint16_t y,uint16_t x,uint8_t first,uint8_t span,uint8_t py,uint8_t rows){
 out[0]=y;out[1]=y>>8;out[2]=x;out[3]=x>>8;out[4]=first;out[5]=span;out[6]=py;out[7]=rows;
}
void m18_init_background_run(uint16_t y,uint16_t x,uint8_t first,uint8_t span,const uint8_t *row_map,uint8_t py,uint8_t rows){
 if(actual_count>=31 || row_map!=map+1){core_result=2;for(;;);}
 record(actual+actual_count++*8,y,x,first,span,py,rows);
 core_clocks[1]++;
}
uint8_t M18TryBackgroundSpan(uint16_t y,uint16_t x,uint8_t first,uint8_t span,const uint8_t *row_map,uint8_t py,uint8_t rows){
 /* Model the setup's separately-tested eligibility rules, with explicit
  * caller-scratch damage on both success and failure. */
 uint16_t width;memcpy(&width,rcproam_vm+4,2);
 uint8_t ri=row_map[first],fast=width==44 && ri!=255;
 for(uint8_t j=0;j<span;j++)if(row_map[first+j]!=(uint8_t)(ri+j))fast=0;
 if(fast){
  if(actual_count>=31 || row_map!=map+1){core_result=2;for(;;);}
  record(actual+actual_count++*8,y,x,first,span,py,rows);core_clocks[0]++;
 }
 __asm__ volatile("ldi r18,0xa5\n\tldi r20,0x5a":::"r18","r20");
 return fast;
}
uint8_t M18FetchBackgroundSpanKnown(uint16_t y,uint16_t x,uint8_t first,uint8_t span,const uint8_t *row_map,uint8_t py,uint8_t rows){
 /* Fail if the walker ever uses the unchecked entry without its contract. */
 if(!M18TryBackgroundSpan(y,x,first,span,row_map,py,rows)){core_result=3;for(;;);}
 core_clocks[2]++;return 1;
}
static void randomize(void){
 for(uint8_t k=0;k<14;k++)rcproam_vm[k]=next();
 uint16_t width=next()%3?44:300;memcpy(rcproam_vm+4,&width,2);
 for(uint8_t k=0;k<33;k++){columns[k]=next();map[k]=next();}
 for(uint8_t k=1;k<=31;k++)if(map[k]==255)map[k]=254;
 restore_parameters[0]=next();restore_parameters[1]=next();
 restore_parameters[2]=(uint16_t)(columns+1);restore_parameters[4]=(uint16_t)(map+1);
 uint8_t py=next()%8;restore_parameters[5]=py;restore_parameters[6]=1+next()%(8-py);
}
static void check(void){
 restore_parameters[3]=count;memcpy(saved_columns,columns,33);memcpy(saved_map,map,33);
 memcpy(saved_vm,rcproam_vm,14);
 memset(actual,0,248);memset(expected,0,248);actual_count=expected_count=0;
 /* Original sorted-column grouping, independent of assembly lookahead. */
 for(uint8_t k=0;k<count;){
  uint8_t first=columns[1+k];if(map[1+first]==255){k++;continue;}
  uint8_t span=1;
  while(k+span<count && columns[1+k+span]==first+span && map[1+columns[1+k+span]]!=255)span++;
  record(expected+expected_count++*8,restore_parameters[0],restore_parameters[1],first,span,restore_parameters[5],restore_parameters[6]);
  k+=span;
 }
 if(!CheckRestoreAbi() || actual_count!=expected_count || memcmp(actual,expected,248) ||
    memcmp(columns,saved_columns,33) || memcmp(map,saved_map,33) || memcmp(saved_vm,rcproam_vm,14)){
  core_result=1;for(;;);
 }
 core_cases++;
}
int main(void){
 /* Every subset of sixteen columns, including empty/full lists. */
 for(uint32_t mask=0;mask<65536UL;mask++){
  randomize();count=0;
  for(uint8_t k=0;k<16;k++)if(mask&(1UL<<k))columns[1+count++]=k;
  if(mask%3==0)for(uint8_t k=0;k<31;k++)if((k+mask)%3==0)map[1+k]=255;
  check();
 }
 /* Every contiguous span and every single hole (plus no-hole case). */
 for(uint8_t first=0;first<31;first++)for(uint8_t span=1;span<=31-first;span++)for(uint8_t hole=0;hole<=span;hole++){
  randomize();count=span;for(uint8_t j=0;j<span;j++)columns[1+j]=first+j;
  for(uint8_t j=0;j<span;j++)map[1+first+j]=j;
  if(hole<span)map[1+first+hole]=255;check();
 }
 for(uint32_t n=0;n<100000UL;n++){
  randomize();uint32_t mask=next();count=0;
  for(uint8_t k=0;k<31;k++){
   if(mask&(1UL<<k))columns[1+count++]=k;
   if(n%5==0 || next()%5==0)map[1+k]=255;
  }
  check();
 }
 core_result=165;for(;;);
}
