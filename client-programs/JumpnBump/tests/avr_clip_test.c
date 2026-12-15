#include <stdint.h>
#include <string.h>
volatile uint8_t core_result;
volatile uint32_t core_cases,core_clocks[54];
uint8_t clip_sprite[20],clip_result[4],clip_start,clip_end;
extern uint8_t CheckClipAbi(void);
static uint32_t rng=0x438fea1d;
static uint32_t next(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void check(int16_t x,int16_t y,uint8_t w,uint8_t h,uint8_t start,uint8_t end){
 uint8_t saved[20],expected[4]={0};
 for(uint8_t k=0;k<20;k++)clip_sprite[k]=next();
 memcpy(clip_sprite+2,&x,2);memcpy(clip_sprite+4,&y,2);
 clip_sprite[6]=w;clip_sprite[7]=h;
 memcpy(saved,clip_sprite,20);clip_start=start;clip_end=end;
 /* Independent widened rectangle intersection, avoiding signed overflow. */
 int32_t left=x>0?x:0,right=(int32_t)x+w;
 int32_t top=y>start?y:start,bottom=(int32_t)y+h;
 if(right>240)right=240;if(bottom>end+1)bottom=end+1;
 if(left<right && top<bottom){
  expected[0]=left-x;expected[1]=top-y;expected[2]=right-left;expected[3]=bottom-top;
 }
 if(!CheckClipAbi() || memcmp(expected,clip_result,4) || memcmp(saved,clip_sprite,20)){
  core_result=1;for(;;);
 }
 core_cases++;
}
int main(void){
 uint16_t value=0;
 do{check((int16_t)value,0,16,16,0,7);}while(++value);
 do{check(0,(int16_t)value,16,16,84,91);}while(++value);
 const int16_t edge_y[]={-16,-1,0,159,167,168};
 for(uint8_t w=1;w<=16;w++)for(uint8_t h=1;h<=16;h++)for(int16_t x=-16;x<=240;x++){
  uint8_t start=next()%168,end=start+7;if(end>167)end=167;
  check(x,edge_y[next()%6],w,h,start,end);
 }
 for(uint32_t n=0;n<100000UL;n++){
  int16_t x,y;
  if(n&1){x=(int16_t)(next()%304)-32;y=(int16_t)(next()%232)-32;}
  else{x=next();y=next();}
  uint8_t start=next()%168,end=start+next()%8;if(end>167)end=167;
  check(x,y,1+next()%16,1+next()%16,start,end);
 }
 core_result=165;for(;;);
}
