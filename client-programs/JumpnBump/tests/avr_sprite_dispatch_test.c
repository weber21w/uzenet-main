#include <stdint.h>
#include <string.h>
volatile uint8_t core_result;
volatile uint32_t core_cases,core_clocks[54];
uint8_t dispatch_sprite[20],dispatch_map[35],dispatch_parameters[12];
static uint8_t actual[14],expected[14];
static uint8_t forced_line=255,forced_tile,forced_fine,forced_len;
extern uint8_t CheckDispatchAbi(void);
static uint32_t rng=0x46ac319d;
static uint32_t next(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void put(uint8_t *p,uint16_t n){p[0]=n;p[1]=n>>8;}
void M18CompositeMaterialRows(const void *s,uint8_t sy,uint8_t rows,uint8_t offset,uint8_t sx,const uint8_t *map,uint8_t count){
 actual[0]++;actual[1]=1;put(actual+2,(uintptr_t)s);actual[4]=sy;actual[5]=rows;
 actual[6]=offset;actual[7]=sx;put(actual+8,(uintptr_t)map);actual[10]=count;core_clocks[0]++;
}
void m18_composite_sprite_run_split(const void *s,uint8_t line,uint8_t len,uint8_t tile,uint8_t fine,const uint8_t *map){
 actual[0]++;actual[1]=2;put(actual+2,(uintptr_t)s);actual[4]=line;actual[5]=len;
 actual[6]=tile;actual[7]=fine;put(actual+8,(uintptr_t)map);core_clocks[1]++;
}
static void check(int16_t x,int16_t y,uint8_t variant){
 uint8_t saved[20],savedmap[35];
 uint8_t *s=dispatch_sprite+2,*map=dispatch_map+2;
 for(uint8_t i=0;i<20;i++)dispatch_sprite[i]=next();
 for(uint8_t i=0;i<35;i++)dispatch_map[i]=next();
 put(s,x);put(s+2,y);s[4]=s[5]=16;s[6]=(next()&1)?0:16;s[7]=(next()&1)?0:2;
 put(s+8,0x3210);put(s+10,0x4567);put(s+12,0x5180);
 switch(variant){case 1:s[4]=1+next()%15;break;case 2:s[5]=1+next()%15;break;
 case 3:s[6]=17;break;case 4:s[7]=3;break;case 5:put(s+10,0);break;case 6:put(s+12,0);break;}
 uint8_t line=next()%168,tile=next()%8,len=1+next()%(8-tile),fine=next()%8;
 if(forced_line!=255){line=forced_line;tile=forced_tile;len=forced_len;fine=forced_fine;}
 if(len>168-line)len=168-line;
 put(dispatch_parameters,(uintptr_t)s);dispatch_parameters[2]=line;dispatch_parameters[4]=len;
 dispatch_parameters[6]=tile;dispatch_parameters[8]=fine;put(dispatch_parameters+10,(uintptr_t)map);
 memset(actual,0,sizeof(actual));memset(expected,0,sizeof(expected));
 if(variant){expected[0]=1;expected[1]=2;put(expected+2,(uintptr_t)s);expected[4]=line;expected[5]=len;
  expected[6]=tile;expected[7]=fine;put(expected+8,(uintptr_t)map);
 }else{
  int32_t left=x>0?x:0,right=(int32_t)x+16,top=y>line?y:line,bottom=(int32_t)y+16;
  if(right>240)right=240;if(bottom>line+len)bottom=line+len;
  if(left<right && top<bottom){expected[0]=1;expected[1]=1;put(expected+2,(uintptr_t)s);
   expected[4]=top-y;expected[5]=bottom-top;expected[6]=(tile+top-line)*8+((fine+left)&7);
   expected[7]=left-x;put(expected+8,(uintptr_t)(map+((fine+left)>>3)));expected[10]=right-left;
  }else core_clocks[2]++;
 }
 memcpy(saved,dispatch_sprite,20);memcpy(savedmap,dispatch_map,35);
 if(!CheckDispatchAbi() || memcmp(actual,expected,14) || memcmp(saved,dispatch_sprite,20) || memcmp(savedmap,dispatch_map,35)){
  core_result=1;for(;;);
 }
 core_cases++;
}
int main(void){
 uint16_t v=0;do{check((int16_t)v,0,0);}while(++v);
 do{check(0,(int16_t)v,0);}while(++v);
 /* Every horizontal fine offset, tile row and legal run length, with
  * visible source-row offsets throughout the 16-row material shape. */
 forced_line=84;
 for(int16_t x=-16;x<=240;x++)for(forced_fine=0;forced_fine<8;forced_fine++)
  for(forced_tile=0;forced_tile<8;forced_tile++)for(forced_len=1;forced_len<=8-forced_tile;forced_len++)
   check(x,69+next()%16,0);
 forced_line=255;
 for(uint32_t n=0;n<100000UL;n++){
  int16_t x=(n&1)?(int16_t)(next()%304)-32:(int16_t)next();
  int16_t y=(n&1)?(int16_t)(next()%232)-32:(int16_t)next();
  check(x,y,n%7);
 }
 core_result=165;for(;;);
}
